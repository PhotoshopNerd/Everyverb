#pragma once
#include "NodeFactory.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <memory>
#include <queue>
#include <unordered_map>
#include <utility>
#include <vector>

namespace Everyverb
{

class DynamicReverbGraph
{
public:
    static constexpr int GraphInputId    = 0;
    static constexpr int GraphOutputId   = -1;
    static constexpr int MaxTrackedNodes = 64;

    struct Connection
    {
        int fromNodeId = -1;
        int toNodeId   = -1;

        bool operator==(const Connection& other) const noexcept
        {
            return fromNodeId == other.fromNodeId && toNodeId == other.toNodeId;
        }
    };

    DynamicReverbGraph()
    {
        for (auto& lvl : nodeLevels)
            lvl.store(0.0f, std::memory_order_relaxed);
    }

    void prepare(double newSampleRate, int newMaxBlockSize)
    {
        const juce::SpinLock::ScopedLockType lock(graphLock);
        sampleRate   = std::max(8000.0, newSampleRate);
        maxBlockSize = std::max(64, newMaxBlockSize);

        dcCoeff = std::clamp(1.0f - static_cast<float>(125.6637 / sampleRate), 0.95f, 0.9995f);

        for (auto& [id, node] : ownedNodes)
            if (node)
                node->prepare(sampleRate, maxBlockSize);

        allocateScratchBuffers();
        resetFeedbackState();
    }

    void reset()
    {
        const juce::SpinLock::ScopedLockType lock(graphLock);
        for (auto& [id, node] : ownedNodes)
            if (node)
                node->reset();

        resetFeedbackState();
    }

    void clearGraph()
    {
        const juce::SpinLock::ScopedLockType lock(graphLock);
        connections.clear();
        ownedNodes.clear();
        executionPlan.clear();
        outputFeeds.clear();
        nextNodeId = 1;

        for (auto& lvl : nodeLevels)
            lvl.store(0.0f, std::memory_order_relaxed);

        resetFeedbackState();
    }

    int addNode(ReverbNodeType type)
    {
        auto instance = NodeFactory::create(type);
        if (!instance)
            return -1;

        instance->prepare(sampleRate, maxBlockSize);

        const juce::SpinLock::ScopedLockType lock(graphLock);
        const int assignedId = nextNodeId++;
        ownedNodes[assignedId] = std::move(instance);
        rebuildExecutionPlanLocked();
        return assignedId;
    }

    void removeNode(int nodeId)
    {
        const juce::SpinLock::ScopedLockType lock(graphLock);
        connections.erase(
            std::remove_if(connections.begin(), connections.end(),
                           [nodeId](const Connection& c)
                           {
                               return c.fromNodeId == nodeId || c.toNodeId == nodeId;
                           }),
            connections.end());

        ownedNodes.erase(nodeId);
        if (nodeId >= 0 && nodeId < MaxTrackedNodes - 1)
            nodeLevels[static_cast<size_t>(nodeId)].store(0.0f, std::memory_order_relaxed);

        rebuildExecutionPlanLocked();
    }

    bool connect(int fromNodeId, int toNodeId)
    {
        if (fromNodeId == toNodeId || fromNodeId == GraphOutputId || toNodeId == GraphInputId)
            return false;

        const juce::SpinLock::ScopedLockType lock(graphLock);

        const Connection candidate { fromNodeId, toNodeId };
        if (std::find(connections.begin(), connections.end(), candidate) != connections.end())
            return true;

        connections.push_back(candidate);
        if (!rebuildExecutionPlanLocked())
        {
            connections.pop_back();
            rebuildExecutionPlanLocked();
            return false;
        }
        return true;
    }

    void disconnect(int fromNodeId, int toNodeId)
    {
        const juce::SpinLock::ScopedLockType lock(graphLock);
        const Connection target { fromNodeId, toNodeId };
        connections.erase(std::remove(connections.begin(), connections.end(), target), connections.end());
        rebuildExecutionPlanLocked();
    }

    void setGlobalFeedback(float feedbackAmount) noexcept
    {
        globalFeedback.store(std::clamp(feedbackAmount, 0.0f, 0.95f), std::memory_order_relaxed);
    }

    void setNodeParameter(int nodeId, int paramId, float normalizedValue) noexcept
    {
        const juce::SpinLock::ScopedTryLockType tryLock(graphLock);
        if (!tryLock.isLocked())
            return;

        auto it = ownedNodes.find(nodeId);
        if (it != ownedNodes.end() && it->second)
            it->second->setNormalizedParam(paramId, normalizedValue);
    }

    void setHostBpm(double bpm) noexcept
    {
        const juce::SpinLock::ScopedTryLockType tryLock(graphLock);
        if (!tryLock.isLocked())
            return;

        for (auto& [id, node] : ownedNodes)
            if (auto* stepVerb = dynamic_cast<StepVerbNode*>(node.get()))
                stepVerb->setHostBpm(bpm);
    }

    float getNodeOutputLevel(int nodeId) const noexcept
    {
        if (nodeId == GraphOutputId)
            return nodeLevels[MaxTrackedNodes - 1].load(std::memory_order_relaxed);
        if (nodeId >= 0 && nodeId < MaxTrackedNodes - 1)
            return nodeLevels[static_cast<size_t>(nodeId)].load(std::memory_order_relaxed);
        return 0.0f;
    }

    void setStepVerbGate(int nodeId, int stepIndex, float gateLevel) noexcept
    {
        const juce::SpinLock::ScopedTryLockType tryLock(graphLock);
        if (!tryLock.isLocked())
            return;

        auto it = ownedNodes.find(nodeId);
        if (it != ownedNodes.end())
            if (auto* sv = dynamic_cast<StepVerbNode*>(it->second.get()))
                sv->setStepGate(stepIndex, gateLevel);
    }

    void setStepVerbSemitones(int nodeId, int stepIndex, float semitones) noexcept
    {
        const juce::SpinLock::ScopedTryLockType tryLock(graphLock);
        if (!tryLock.isLocked())
            return;

        auto it = ownedNodes.find(nodeId);
        if (it != ownedNodes.end())
            if (auto* sv = dynamic_cast<StepVerbNode*>(it->second.get()))
                sv->setStepSemitones(stepIndex, semitones);
    }

    int getStepVerbActiveStep(int nodeId) const noexcept
    {
        const juce::SpinLock::ScopedTryLockType tryLock(graphLock);
        if (!tryLock.isLocked())
            return -1;

        auto it = ownedNodes.find(nodeId);
        if (it != ownedNodes.end())
            if (const auto* sv = dynamic_cast<const StepVerbNode*>(it->second.get()))
                return sv->getCurrentStep();
        return -1;
    }

    bool getStepVerbPattern(int nodeId,
                            std::array<float, StepVerbNode::NumSteps>& outGates,
                            std::array<float, StepVerbNode::NumSteps>& outSemitones) const noexcept
    {
        const juce::SpinLock::ScopedTryLockType tryLock(graphLock);
        if (!tryLock.isLocked())
            return false;

        auto it = ownedNodes.find(nodeId);
        if (it != ownedNodes.end())
        {
            if (const auto* sv = dynamic_cast<const StepVerbNode*>(it->second.get()))
            {
                for (int i = 0; i < StepVerbNode::NumSteps; ++i)
                {
                    outGates[static_cast<size_t>(i)]     = sv->getStepGate(i);
                    outSemitones[static_cast<size_t>(i)] = sv->getStepSemitones(i);
                }
                return true;
            }
        }
        return false;
    }

    void process(const juce::AudioBuffer<float>& dryInput,
                 juce::AudioBuffer<float>& wetOutput,
                 int numSamples) noexcept
    {
        juce::ScopedNoDenormals noDenormals;

        if (numSamples <= 0 || wetOutput.getNumChannels() < 2)
            return;

        wetOutput.clear(0, numSamples);

        const juce::SpinLock::ScopedTryLockType tryLock(graphLock);
        if (!tryLock.isLocked() || numSamples > maxBlockSize)
            return;

        const float inRms = dryInput.getRMSLevel(0, 0, numSamples);
        const float prevIn = nodeLevels[0].load(std::memory_order_relaxed);
        nodeLevels[0].store(std::max(inRms, prevIn * 0.82f), std::memory_order_relaxed);

        if (executionPlan.empty() || outputFeeds.empty())
            return;

        const float fbGain = globalFeedback.load(std::memory_order_relaxed);

        for (const auto& step : executionPlan)
        {
            if (step.node == nullptr || step.bufferSlot < 0)
                continue;

            sumInBuffer.clear(0, numSamples);

            const float inputScale = step.inputSources.size() > 1
                                         ? (1.0f / std::sqrt(static_cast<float>(step.inputSources.size())))
                                         : 1.0f;

            for (const auto& src : step.inputSources)
            {
                if (src.isGraphInput)
                {
                    for (int ch = 0; ch < 2; ++ch)
                    {
                        const int dryCh = std::min(ch, dryInput.getNumChannels() - 1);
                        sumInBuffer.addFrom(ch, 0, dryInput, dryCh, 0, numSamples, inputScale);

                        if (fbGain > 0.0001f)
                            sumInBuffer.addFrom(ch, 0, feedbackBuffer, ch, 0, numSamples, fbGain * inputScale);
                    }
                }
                else if (src.sourceSlot >= 0 && src.sourceSlot < static_cast<int>(nodeOutputBuffers.size()))
                {
                    const auto& srcBuf = nodeOutputBuffers[static_cast<size_t>(src.sourceSlot)];
                    for (int ch = 0; ch < 2; ++ch)
                        sumInBuffer.addFrom(ch, 0, srcBuf, ch, 0, numSamples, inputScale);
                }
            }

            auto& outBuf = nodeOutputBuffers[static_cast<size_t>(step.bufferSlot)];
            outBuf.clear(0, numSamples);
            step.node->process(sumInBuffer, outBuf, numSamples);

            // Soft inter-stage headroom limiter so chained reverbs cannot build up runaway feedback
            constexpr float stageDrive = 0.75f;
            constexpr float invStageDrive = 1.0f / stageDrive;
            for (int ch = 0; ch < 2; ++ch)
            {
                float* outPtr = outBuf.getWritePointer(ch);
                for (int n = 0; n < numSamples; ++n)
                    outPtr[n] = std::tanh(outPtr[n] * stageDrive) * invStageDrive;
            }

            if (step.nodeId >= 1 && step.nodeId < MaxTrackedNodes - 1)
            {
                const float rms  = outBuf.getRMSLevel(0, 0, numSamples);
                const float prev = nodeLevels[static_cast<size_t>(step.nodeId)].load(std::memory_order_relaxed);
                nodeLevels[static_cast<size_t>(step.nodeId)].store(std::max(rms, prev * 0.82f),
                                                                   std::memory_order_relaxed);
            }
        }

        const float outputScale = outputFeeds.size() > 1
                                      ? (1.0f / std::sqrt(static_cast<float>(outputFeeds.size())))
                                      : 1.0f;

        for (int slot : outputFeeds)
        {
            if (slot >= 0 && slot < static_cast<int>(nodeOutputBuffers.size()))
            {
                const auto& srcBuf = nodeOutputBuffers[static_cast<size_t>(slot)];
                for (int ch = 0; ch < 2; ++ch)
                    wetOutput.addFrom(ch, 0, srcBuf, ch, 0, numSamples, outputScale);
            }
        }

        const float outRms  = wetOutput.getRMSLevel(0, 0, numSamples);
        const float prevOut = nodeLevels[MaxTrackedNodes - 1].load(std::memory_order_relaxed);
        nodeLevels[MaxTrackedNodes - 1].store(std::max(outRms, prevOut * 0.82f), std::memory_order_relaxed);

        for (int ch = 0; ch < 2; ++ch)
        {
            const float* wetPtr = wetOutput.getReadPointer(ch);
            float* fbPtr        = feedbackBuffer.getWritePointer(ch);
            float prevDcIn      = fbDcIn[static_cast<size_t>(ch)];
            float prevOutDc     = fbDcOut[static_cast<size_t>(ch)];

            for (int n = 0; n < numSamples; ++n)
            {
                const float x  = wetPtr[n];
                const float dc = x - prevDcIn + dcCoeff * prevOutDc;
                prevDcIn  = x;
                prevOutDc = dc;
                fbPtr[n]  = std::tanh(dc);
            }

            fbDcIn[static_cast<size_t>(ch)]  = prevDcIn;
            fbDcOut[static_cast<size_t>(ch)] = prevOutDc;
        }
    }

private:
    struct InputSource
    {
        bool isGraphInput = false;
        int  sourceSlot   = -1;
    };

    struct ExecutionStep
    {
        int                      nodeId     = -1;
        ReverbNodeBase*          node       = nullptr;
        int                      bufferSlot = -1;
        std::vector<InputSource> inputSources;
    };

    void allocateScratchBuffers()
    {
        sumInBuffer.setSize(2, maxBlockSize, false, true, false);
        feedbackBuffer.setSize(2, maxBlockSize, false, true, false);

        const size_t requiredSlots = std::max<size_t>(8, ownedNodes.size());
        if (nodeOutputBuffers.size() < requiredSlots)
            nodeOutputBuffers.resize(requiredSlots);

        for (auto& buf : nodeOutputBuffers)
            buf.setSize(2, maxBlockSize, false, true, false);
    }

    void resetFeedbackState() noexcept
    {
        feedbackBuffer.clear();
        fbDcIn  = { 0.0f, 0.0f };
        fbDcOut = { 0.0f, 0.0f };
    }

    bool rebuildExecutionPlanLocked()
    {
        std::unordered_map<int, int> inDegree;
        std::unordered_map<int, std::vector<int>> adjacency;
        std::unordered_map<int, int> nodeToSlot;

        int slotIndex = 0;
        for (const auto& [id, ptr] : ownedNodes)
        {
            inDegree[id]   = 0;
            nodeToSlot[id] = slotIndex++;
        }

        for (const auto& c : connections)
        {
            if (c.fromNodeId != GraphInputId &&
                c.toNodeId != GraphOutputId &&
                ownedNodes.count(c.fromNodeId) &&
                ownedNodes.count(c.toNodeId))
            {
                adjacency[c.fromNodeId].push_back(c.toNodeId);
                inDegree[c.toNodeId]++;
            }
        }

        std::queue<int> ready;
        for (const auto& [id, deg] : inDegree)
            if (deg == 0)
                ready.push(id);

        std::vector<int> sortedIds;
        sortedIds.reserve(ownedNodes.size());

        while (!ready.empty())
        {
            const int current = ready.front();
            ready.pop();
            sortedIds.push_back(current);

            for (int next : adjacency[current])
                if (--inDegree[next] == 0)
                    ready.push(next);
        }

        if (sortedIds.size() != ownedNodes.size())
            return false;

        std::vector<ExecutionStep> newPlan;
        newPlan.reserve(sortedIds.size());

        for (int id : sortedIds)
        {
            ExecutionStep step;
            step.nodeId     = id;
            step.node       = ownedNodes[id].get();
            step.bufferSlot = nodeToSlot[id];

            for (const auto& c : connections)
            {
                if (c.toNodeId == id)
                {
                    if (c.fromNodeId == GraphInputId)
                        step.inputSources.push_back({ true, -1 });
                    else if (nodeToSlot.count(c.fromNodeId))
                        step.inputSources.push_back({ false, nodeToSlot[c.fromNodeId] });
                }
            }

            newPlan.push_back(std::move(step));
        }

        std::vector<int> newOutputFeeds;
        for (const auto& c : connections)
            if (c.toNodeId == GraphOutputId && nodeToSlot.count(c.fromNodeId))
                newOutputFeeds.push_back(nodeToSlot[c.fromNodeId]);

        allocateScratchBuffers();
        executionPlan = std::move(newPlan);
        outputFeeds   = std::move(newOutputFeeds);
        return true;
    }

    mutable juce::SpinLock graphLock;

    double sampleRate   = 44100.0;
    int    maxBlockSize = 512;
    int    nextNodeId   = 1;
    float  dcCoeff      = 0.997f;

    std::unordered_map<int, std::unique_ptr<ReverbNodeBase>> ownedNodes;
    std::vector<Connection>    connections;
    std::vector<ExecutionStep> executionPlan;
    std::vector<int>           outputFeeds;

    std::vector<juce::AudioBuffer<float>> nodeOutputBuffers;
    juce::AudioBuffer<float>              sumInBuffer;
    juce::AudioBuffer<float>              feedbackBuffer;

    std::array<float, 2> fbDcIn  { 0.0f, 0.0f };
    std::array<float, 2> fbDcOut { 0.0f, 0.0f };

    std::atomic<float> globalFeedback { 0.0f };
    std::array<std::atomic<float>, MaxTrackedNodes> nodeLevels {};
};

} // namespace Everyverb
