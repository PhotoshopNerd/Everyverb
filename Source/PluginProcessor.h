#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "DSP/DynamicReverbGraph.h"
#include "DSP/ModulationMatrix.h"
#include "State/EveryverbState.h"
#include "State/MidiControlManager.h"
#include "State/PresetManager.h"
#include "UI/NodeInspectorPanel.h"
#include <array>
#include <atomic>
#include <unordered_map>
#include <vector>

class EveryverbAudioProcessor final : public juce::AudioProcessor
{
public:
    EveryverbAudioProcessor();
    ~EveryverbAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 12.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Default"; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    //==========================================================================
    // State, MIDI, Preset & Graph Management API
    //==========================================================================
    juce::AudioProcessorValueTreeState& getAPVTS() noexcept          { return apvts; }
    juce::UndoManager&                  getUndoManager() noexcept    { return undoManager; }
    Everyverb::PresetManager&           getPresetManager() noexcept  { return presetManager; }
    Everyverb::MidiControlManager&      getMidiController() noexcept { return midiController; }

    const Everyverb::GraphSnapshot& getGraphSnapshot() const noexcept { return currentSnapshot; }
    float getNodeOutputLevel(int uiNodeId) const noexcept;

    int  addModularNode(Everyverb::ReverbNodeType type, const juce::String& name, float uiX, float uiY);
    void removeModularNode(int uiNodeId);
    void moveModularNode(int uiNodeId, float uiX, float uiY);
    bool connectModularNodes(int fromUiId, int toUiId);
    void disconnectModularNodes(int fromUiId, int toUiId);
    void setNodeParameter(int uiNodeId, int paramId, float normalizedValue);

    void setNodeModRoute(const Everyverb::NodeModRoute& route);
    const std::vector<Everyverb::NodeModRoute>& getActiveModRoutes() const noexcept { return activeModRoutes; }

    void setStepVerbGate(int uiNodeId, int stepIdx, float gate);
    void setStepVerbSemitones(int uiNodeId, int stepIdx, float semitones);
    int  getStepVerbActiveStep(int uiNodeId) const noexcept;
    bool getStepVerbPattern(int uiNodeId,
                            std::array<float, Everyverb::StepVerbNode::NumSteps>& outGates,
                            std::array<float, Everyverb::StepVerbNode::NumSteps>& outSemitones) const noexcept;

    std::vector<Everyverb::NodeInspectorPanel::ParamDescriptor> getNodeDescriptors(int uiNodeId) const;

private:
    static constexpr int MaxRtNodes  = 64;
    static constexpr int MaxRtParams = 8;
    static constexpr int MaxRtRoutes = 4;

    struct RtModRoute
    {
        std::atomic<bool>  enabled       { false };
        std::atomic<int>   source        { 0 };
        std::atomic<int>   targetDspId   { -1 };
        std::atomic<int>   targetParamId { -1 };
        std::atomic<float> depth         { 0.0f };
    };

    int toGraphId(int uiNodeId) const noexcept;
    void applySnapshotToDSP(const Everyverb::GraphSnapshot& snap);
    void syncModRoutesToAudioThread();

    juce::UndoManager                     undoManager;
    juce::AudioProcessorValueTreeState    apvts;
    Everyverb::PresetManager              presetManager  { apvts };
    Everyverb::MidiControlManager         midiController { apvts };

    Everyverb::DynamicReverbGraph         reverbGraph;
    Everyverb::ModulationMatrix           modMatrix;

    Everyverb::GraphSnapshot              currentSnapshot;
    std::unordered_map<int, int>          uiToDspId;
    std::vector<Everyverb::NodeModRoute>  activeModRoutes;

    std::array<std::array<std::atomic<float>, MaxRtParams>, MaxRtNodes> rtBaseNodeParams {};
    std::array<RtModRoute, MaxRtRoutes>                                 rtModRoutes {};

    juce::AudioBuffer<float> wetScratchBuffer;
    float smoothedMix     = 0.35f;
    float smoothedOutGain = 1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EveryverbAudioProcessor)
};
