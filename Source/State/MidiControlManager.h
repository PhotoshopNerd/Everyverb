#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "EveryverbState.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <functional>
#include <vector>

namespace Everyverb
{

enum class MidiTargetKind : int
{
    None        = 0,
    GlobalAPVTS = 1,
    NodeParam   = 2
};

struct MidiCCMapping
{
    int            id            = -1;
    int            midiChannel   = 0;   // 0 = Omni, 1..16 = specific channel
    int            ccNumber      = -1;  // 0..127
    MidiTargetKind targetKind    = MidiTargetKind::None;
    juce::String   globalParamId;
    int            targetNodeId  = -1;
    int            targetParamId = -1;
    float          minRange      = 0.0f;
    float          maxRange      = 1.0f;
    bool           enabled       = true;
};

//==============================================================================
class MidiControlManager : private juce::AsyncUpdater
{
public:
    static constexpr int MaxMappings = 64;

    std::function<void(int uiNodeId, int paramId, float normalizedValue)> onNodeParamFromMidi;
    std::function<void(int presetIndex)>                                  onProgramChangePreset;
    std::function<void()>                                                 onMappingsChanged;

    explicit MidiControlManager(juce::AudioProcessorValueTreeState& apvtsRef)
        : apvts(apvtsRef)
    {
        for (size_t i = 0; i < GlobalParamIds.size(); ++i)
            pendingGlobalValues[i].store(-1.0f, std::memory_order_relaxed);
    }

    ~MidiControlManager() override
    {
        cancelPendingUpdate();
    }

    void armLearnForGlobalParam(const juce::String& paramId)
    {
        const int idx = indexOfGlobalParam(paramId);
        if (idx < 0)
            return;

        learnTargetKind.store(static_cast<int>(MidiTargetKind::GlobalAPVTS), std::memory_order_relaxed);
        learnGlobalIndex.store(idx, std::memory_order_relaxed);
        learnNodeId.store(-1, std::memory_order_relaxed);
        learnParamId.store(-1, std::memory_order_relaxed);
        learnArmed.store(true, std::memory_order_release);
    }

    void armLearnForNodeParam(int uiNodeId, int paramId)
    {
        learnTargetKind.store(static_cast<int>(MidiTargetKind::NodeParam), std::memory_order_relaxed);
        learnGlobalIndex.store(-1, std::memory_order_relaxed);
        learnNodeId.store(uiNodeId, std::memory_order_relaxed);
        learnParamId.store(paramId, std::memory_order_relaxed);
        learnArmed.store(true, std::memory_order_release);
    }

    void cancelLearn() noexcept
    {
        learnArmed.store(false, std::memory_order_release);
    }

    bool isLearnArmed() const noexcept
    {
        return learnArmed.load(std::memory_order_acquire);
    }

    void addOrReplaceMapping(MidiCCMapping mapping)
    {
        mappings.erase(
            std::remove_if(mappings.begin(), mappings.end(),
                           [&mapping](const MidiCCMapping& existing)
                           {
                               if (existing.targetKind != mapping.targetKind)
                                   return false;
                               if (mapping.targetKind == MidiTargetKind::GlobalAPVTS)
                                   return existing.globalParamId == mapping.globalParamId;
                               return existing.targetNodeId == mapping.targetNodeId
                                   && existing.targetParamId == mapping.targetParamId;
                           }),
            mappings.end());

        if (static_cast<int>(mappings.size()) >= MaxMappings)
            mappings.erase(mappings.begin());

        if (mapping.id < 0)
            mapping.id = nextMappingId++;

        mappings.push_back(std::move(mapping));
        syncMappingsToAudioThread();

        if (onMappingsChanged)
            onMappingsChanged();
    }

    void removeMappingForGlobalParam(const juce::String& paramId)
    {
        mappings.erase(
            std::remove_if(mappings.begin(), mappings.end(),
                           [&paramId](const MidiCCMapping& m)
                           {
                               return m.targetKind == MidiTargetKind::GlobalAPVTS
                                   && m.globalParamId == paramId;
                           }),
            mappings.end());

        syncMappingsToAudioThread();
        if (onMappingsChanged)
            onMappingsChanged();
    }

    void removeMappingForNodeParam(int uiNodeId, int paramId)
    {
        mappings.erase(
            std::remove_if(mappings.begin(), mappings.end(),
                           [uiNodeId, paramId](const MidiCCMapping& m)
                           {
                               return m.targetKind == MidiTargetKind::NodeParam
                                   && m.targetNodeId == uiNodeId
                                   && m.targetParamId == paramId;
                           }),
            mappings.end());

        syncMappingsToAudioThread();
        if (onMappingsChanged)
            onMappingsChanged();
    }

    void removeMappingsForDeletedNode(int uiNodeId)
    {
        mappings.erase(
            std::remove_if(mappings.begin(), mappings.end(),
                           [uiNodeId](const MidiCCMapping& m)
                           {
                               return m.targetKind == MidiTargetKind::NodeParam
                                   && m.targetNodeId == uiNodeId;
                           }),
            mappings.end());

        syncMappingsToAudioThread();
    }

    void clearAllMappings()
    {
        mappings.clear();
        syncMappingsToAudioThread();
        if (onMappingsChanged)
            onMappingsChanged();
    }

    const MidiCCMapping* findMappingForGlobalParam(const juce::String& paramId) const noexcept
    {
        for (const auto& m : mappings)
            if (m.targetKind == MidiTargetKind::GlobalAPVTS && m.globalParamId == paramId)
                return &m;
        return nullptr;
    }

    const MidiCCMapping* findMappingForNodeParam(int uiNodeId, int paramId) const noexcept
    {
        for (const auto& m : mappings)
            if (m.targetKind == MidiTargetKind::NodeParam
                && m.targetNodeId == uiNodeId
                && m.targetParamId == paramId)
                return &m;
        return nullptr;
    }

    const std::vector<MidiCCMapping>& getAllMappings() const noexcept
    {
        return mappings;
    }

    void processMidiBuffer(const juce::MidiBuffer& midiMessages,
                           std::function<void(int uiNodeId, int paramId, float normVal)> applyRtNodeParam) noexcept
    {
        bool needsMessageThreadSync = false;

        for (const auto metadata : midiMessages)
        {
            const auto msg = metadata.getMessage();

            if (msg.isController())
            {
                const int cc      = msg.getControllerNumber();
                const int channel = msg.getChannel();
                const float norm  = static_cast<float>(msg.getControllerValue()) / 127.0f;

                if (cc == 0)
                {
                    bankMsb = msg.getControllerValue();
                    continue;
                }
                if (cc == 32)
                {
                    bankLsb = msg.getControllerValue();
                    continue;
                }

                if (cc == 1)
                    modWheelValue.store(norm, std::memory_order_relaxed);

                if (cc >= 120)
                    continue;

                if (learnArmed.exchange(false, std::memory_order_acq_rel))
                {
                    learnedChannel.store(channel, std::memory_order_relaxed);
                    learnedCC.store(cc, std::memory_order_relaxed);
                    hasPendingLearn.store(true, std::memory_order_release);
                    needsMessageThreadSync = true;
                }

                const int count = activeSlotCount.load(std::memory_order_acquire);
                for (int i = 0; i < count; ++i)
                {
                    const auto& slot = rtSlots[static_cast<size_t>(i)];
                    if (!slot.enabled.load(std::memory_order_relaxed))
                        continue;

                    if (slot.ccNumber.load(std::memory_order_relaxed) != cc)
                        continue;

                    const int slotCh = slot.midiChannel.load(std::memory_order_relaxed);
                    if (slotCh != 0 && slotCh != channel)
                        continue;

                    const float minR   = slot.minRange.load(std::memory_order_relaxed);
                    const float maxR   = slot.maxRange.load(std::memory_order_relaxed);
                    const float scaled = std::clamp(minR + norm * (maxR - minR), 0.0f, 1.0f);

                    const auto kind = static_cast<MidiTargetKind>(
                        slot.targetKind.load(std::memory_order_relaxed));

                    if (kind == MidiTargetKind::GlobalAPVTS)
                    {
                        const int gIdx = slot.globalParamIndex.load(std::memory_order_relaxed);
                        if (gIdx >= 0 && gIdx < static_cast<int>(GlobalParamIds.size()))
                        {
                            pendingGlobalValues[static_cast<size_t>(gIdx)].store(scaled, std::memory_order_relaxed);
                            needsMessageThreadSync = true;
                        }
                    }
                    else if (kind == MidiTargetKind::NodeParam)
                    {
                        const int uNode = slot.targetNodeId.load(std::memory_order_relaxed);
                        const int pId   = slot.targetParamId.load(std::memory_order_relaxed);
                        if (applyRtNodeParam)
                            applyRtNodeParam(uNode, pId, scaled);

                        pushPendingNodeSync(uNode, pId, scaled);
                        needsMessageThreadSync = true;
                    }
                }
            }
            else if (msg.isPitchWheel())
            {
                const float bend = std::clamp(
                    static_cast<float>(msg.getPitchWheelValue() - 8192) / 8192.0f, -1.0f, 1.0f);
                pitchBendValue.store(bend, std::memory_order_relaxed);
            }
            else if (msg.isChannelPressure())
            {
                const float pressure = static_cast<float>(msg.getChannelPressureValue()) / 127.0f;
                aftertouchValue.store(pressure, std::memory_order_relaxed);
            }
            else if (msg.isNoteOn())
            {
                lastVelocityValue.store(msg.getFloatVelocity(), std::memory_order_relaxed);
                noteOnTriggerCount.fetch_add(1u, std::memory_order_relaxed);
            }
            else if (msg.isProgramChange())
            {
                const int program = msg.getProgramChangeNumber();
                const int absolutePresetIdx = (bankLsb * 128) + program;
                pendingProgramIndex.store(absolutePresetIdx, std::memory_order_release);
                needsMessageThreadSync = true;
            }
        }

        if (needsMessageThreadSync)
            triggerAsyncUpdate();
    }

    float    getModWheel() const noexcept         { return modWheelValue.load(std::memory_order_relaxed); }
    float    getPitchBend() const noexcept        { return pitchBendValue.load(std::memory_order_relaxed); }
    float    getAftertouch() const noexcept       { return aftertouchValue.load(std::memory_order_relaxed); }
    float    getLastVelocity() const noexcept     { return lastVelocityValue.load(std::memory_order_relaxed); }
    uint32_t getNoteTriggerCount() const noexcept { return noteOnTriggerCount.load(std::memory_order_relaxed); }

    juce::ValueTree serializeMappings() const
    {
        juce::ValueTree tree("MIDI_MAPPINGS");
        for (const auto& m : mappings)
        {
            juce::ValueTree item("CC_MAP");
            item.setProperty("channel",     m.midiChannel, nullptr);
            item.setProperty("cc",          m.ccNumber, nullptr);
            item.setProperty("kind",        static_cast<int>(m.targetKind), nullptr);
            item.setProperty("globalId",    m.globalParamId, nullptr);
            item.setProperty("targetNode",  m.targetNodeId, nullptr);
            item.setProperty("targetParam", m.targetParamId, nullptr);
            item.setProperty("min",         m.minRange, nullptr);
            item.setProperty("max",         m.maxRange, nullptr);
            item.setProperty("enabled",     m.enabled, nullptr);
            tree.appendChild(item, nullptr);
        }
        return tree;
    }

    void deserializeMappings(const juce::ValueTree& tree)
    {
        mappings.clear();
        if (tree.isValid() && tree.hasType("MIDI_MAPPINGS"))
        {
            for (int i = 0; i < tree.getNumChildren(); ++i)
            {
                const auto child = tree.getChild(i);
                if (!child.hasType("CC_MAP"))
                    continue;

                MidiCCMapping m;
                m.id            = nextMappingId++;
                m.midiChannel   = child.getProperty("channel", 0);
                m.ccNumber      = child.getProperty("cc", -1);
                m.targetKind    = static_cast<MidiTargetKind>(static_cast<int>(child.getProperty("kind", 0)));
                m.globalParamId = child.getProperty("globalId", "").toString();
                m.targetNodeId  = child.getProperty("targetNode", -1);
                m.targetParamId = child.getProperty("targetParam", -1);
                m.minRange      = child.getProperty("min", 0.0f);
                m.maxRange      = child.getProperty("max", 1.0f);
                m.enabled       = child.getProperty("enabled", true);

                if (m.ccNumber >= 0 && m.ccNumber <= 127 && m.targetKind != MidiTargetKind::None)
                    mappings.push_back(std::move(m));
            }
        }

        syncMappingsToAudioThread();
        if (onMappingsChanged)
            onMappingsChanged();
    }

private:
    static constexpr std::array<const char*, 19> GlobalParamIds {
        ParamIDs::dryWetMix,
        ParamIDs::globalFeedback,
        ParamIDs::outputGainDb,
        ParamIDs::lfo1Rate,
        ParamIDs::lfo1Shape,
        ParamIDs::lfo2Rate,
        ParamIDs::lfo2Shape,
        ParamIDs::duckThresholdDb,
        ParamIDs::duckAttackMs,
        ParamIDs::duckReleaseMs,
        ParamIDs::duckAmount,
        ParamIDs::macro1,
        ParamIDs::macro2,
        ParamIDs::macro3,
        ParamIDs::macro4,
        ParamIDs::macro5,
        ParamIDs::macro6,
        ParamIDs::macro7,
        ParamIDs::macro8
    };

    struct AtomicCCSlot
    {
        std::atomic<int>   midiChannel      { 0 };
        std::atomic<int>   ccNumber         { -1 };
        std::atomic<int>   targetKind       { 0 };
        std::atomic<int>   globalParamIndex { -1 };
        std::atomic<int>   targetNodeId     { -1 };
        std::atomic<int>   targetParamId    { -1 };
        std::atomic<float> minRange         { 0.0f };
        std::atomic<float> maxRange         { 1.0f };
        std::atomic<bool>  enabled          { false };
    };

    struct PendingNodeParamUpdate
    {
        std::atomic<bool>  dirty   { false };
        std::atomic<int>   nodeId  { -1 };
        std::atomic<int>   paramId { -1 };
        std::atomic<float> value   { 0.0f };
    };

    static int indexOfGlobalParam(const juce::String& paramId) noexcept
    {
        for (size_t i = 0; i < GlobalParamIds.size(); ++i)
            if (paramId == GlobalParamIds[i])
                return static_cast<int>(i);
        return -1;
    }

    void syncMappingsToAudioThread() noexcept
    {
        const int count = std::min(static_cast<int>(mappings.size()), MaxMappings);
        for (int i = 0; i < count; ++i)
        {
            const auto& m = mappings[static_cast<size_t>(i)];
            auto& slot = rtSlots[static_cast<size_t>(i)];
            slot.midiChannel.store(m.midiChannel, std::memory_order_relaxed);
            slot.ccNumber.store(m.ccNumber, std::memory_order_relaxed);
            slot.targetKind.store(static_cast<int>(m.targetKind), std::memory_order_relaxed);
            slot.globalParamIndex.store(indexOfGlobalParam(m.globalParamId), std::memory_order_relaxed);
            slot.targetNodeId.store(m.targetNodeId, std::memory_order_relaxed);
            slot.targetParamId.store(m.targetParamId, std::memory_order_relaxed);
            slot.minRange.store(m.minRange, std::memory_order_relaxed);
            slot.maxRange.store(m.maxRange, std::memory_order_relaxed);
            slot.enabled.store(m.enabled, std::memory_order_relaxed);
        }
        activeSlotCount.store(count, std::memory_order_release);
    }

    void pushPendingNodeSync(int nodeId, int paramId, float value) noexcept
    {
        for (auto& entry : pendingNodeUpdates)
        {
            if (entry.dirty.load(std::memory_order_relaxed)
                && entry.nodeId.load(std::memory_order_relaxed) == nodeId
                && entry.paramId.load(std::memory_order_relaxed) == paramId)
            {
                entry.value.store(value, std::memory_order_relaxed);
                return;
            }
        }
        for (auto& entry : pendingNodeUpdates)
        {
            bool expected = false;
            if (entry.dirty.compare_exchange_strong(expected, true, std::memory_order_acq_rel))
            {
                entry.nodeId.store(nodeId, std::memory_order_relaxed);
                entry.paramId.store(paramId, std::memory_order_relaxed);
                entry.value.store(value, std::memory_order_relaxed);
                return;
            }
        }
    }

    void handleAsyncUpdate() override
    {
        if (hasPendingLearn.exchange(false, std::memory_order_acq_rel))
        {
            MidiCCMapping learned;
            learned.midiChannel = learnedChannel.load(std::memory_order_relaxed);
            learned.ccNumber    = learnedCC.load(std::memory_order_relaxed);
            learned.targetKind  = static_cast<MidiTargetKind>(
                learnTargetKind.load(std::memory_order_relaxed));

            if (learned.targetKind == MidiTargetKind::GlobalAPVTS)
            {
                const int gIdx = learnGlobalIndex.load(std::memory_order_relaxed);
                if (gIdx >= 0 && gIdx < static_cast<int>(GlobalParamIds.size()))
                    learned.globalParamId = GlobalParamIds[static_cast<size_t>(gIdx)];
            }
            else if (learned.targetKind == MidiTargetKind::NodeParam)
            {
                learned.targetNodeId  = learnNodeId.load(std::memory_order_relaxed);
                learned.targetParamId = learnParamId.load(std::memory_order_relaxed);
            }

            if (learned.targetKind != MidiTargetKind::None)
                addOrReplaceMapping(std::move(learned));
        }

        for (size_t i = 0; i < GlobalParamIds.size(); ++i)
        {
            const float val = pendingGlobalValues[i].exchange(-1.0f, std::memory_order_relaxed);
            if (val >= 0.0f)
            {
                if (auto* param = apvts.getParameter(GlobalParamIds[i]))
                    param->setValueNotifyingHost(val);
            }
        }

        for (auto& entry : pendingNodeUpdates)
        {
            if (entry.dirty.exchange(false, std::memory_order_acq_rel))
            {
                if (onNodeParamFromMidi)
                    onNodeParamFromMidi(entry.nodeId.load(std::memory_order_relaxed),
                                        entry.paramId.load(std::memory_order_relaxed),
                                        entry.value.load(std::memory_order_relaxed));
            }
        }

        const int progIdx = pendingProgramIndex.exchange(-1, std::memory_order_acq_rel);
        if (progIdx >= 0 && onProgramChangePreset)
            onProgramChangePreset(progIdx);
    }

    juce::AudioProcessorValueTreeState& apvts;

    std::vector<MidiCCMapping> mappings;
    int nextMappingId = 1;

    std::array<AtomicCCSlot, MaxMappings> rtSlots;
    std::atomic<int> activeSlotCount { 0 };

    std::atomic<bool> learnArmed       { false };
    std::atomic<int>  learnTargetKind  { 0 };
    std::atomic<int>  learnGlobalIndex { -1 };
    std::atomic<int>  learnNodeId      { -1 };
    std::atomic<int>  learnParamId     { -1 };
    std::atomic<bool> hasPendingLearn  { false };
    std::atomic<int>  learnedChannel   { 0 };
    std::atomic<int>  learnedCC        { -1 };

    std::array<std::atomic<float>, GlobalParamIds.size()> pendingGlobalValues {};
    std::array<PendingNodeParamUpdate, 32>                pendingNodeUpdates {};

    std::atomic<float>    modWheelValue      { 0.0f };
    std::atomic<float>    pitchBendValue     { 0.0f };
    std::atomic<float>    aftertouchValue    { 0.0f };
    std::atomic<float>    lastVelocityValue  { 0.0f };
    std::atomic<uint32_t> noteOnTriggerCount { 0u };

    int              bankMsb = 0;
    int              bankLsb = 0;
    std::atomic<int> pendingProgramIndex { -1 };
};

} // namespace Everyverb
