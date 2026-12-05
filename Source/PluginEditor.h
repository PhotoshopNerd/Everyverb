#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "UI/NodeMatrixComponent.h"
#include "UI/AddNodePickerComponent.h"
#include "UI/NodeInspectorPanel.h"
#include "UI/ModulationPanelComponent.h"
#include "UI/MacroStripComponent.h"
#include "UI/MidiLearnBannerComponent.h"
#include "UI/NodeThemeLookAndFeel.h"
#include <functional>
#include <memory>
#include <vector>

class EveryverbEditor final : public juce::AudioProcessorEditor,
                              private juce::Timer
{
public:
    explicit EveryverbEditor(EveryverbAudioProcessor& processor);
    ~EveryverbEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress& key) override;

    void syncSelectedNodeInspector();

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;

    void timerCallback() override;
    void rebuildPresetDropdown();
    void inspectAndSyncNode(int nodeId, Everyverb::ReverbNodeType type,
                            const juce::String& name, bool syncStepGrid);
    void armMidiLearnWithBanner(const juce::String& targetLabel, std::function<void()> armAction);
    void cancelMidiLearnAndHideBanner();

    EveryverbAudioProcessor& audioProcessor;

    NodeThemeLookAndFeel editorLookAndFeel;

    juce::TooltipWindow tooltipWindow { this, 500 };

    // Top Header Controls
    juce::Label      brandLabel;
    juce::TextButton addNodeButton      { "+ Add Reverb" };
    juce::TextButton modToggleButton    { "Modulation" };
    juce::TextButton macrosToggleButton { "Macros" };

    juce::ComboBox   presetBox;
    juce::TextButton savePresetButton   { "Save" };
    juce::TextButton initPresetButton   { "Init" };
    juce::TextButton undoButton         { "Undo" };
    juce::TextButton redoButton         { "Redo" };

    juce::Slider mixSlider, feedbackSlider, duckSlider, outputSlider;
    juce::Label  mixLabel, feedbackLabel, duckLabel, outputLabel;

    std::unique_ptr<SliderAttachment> mixAtt, feedbackAtt, duckAtt, outputAtt;

    // Collapsible Strips & Banners
    Everyverb::MacroStripComponent      macroStrip;
    Everyverb::MidiLearnBannerComponent midiLearnBanner;

    // Workspace Components
    Everyverb::NodeMatrixComponent      nodeMatrix;
    Everyverb::AddNodePickerComponent   addNodePicker;
    Everyverb::ModulationPanelComponent modPanel;
    Everyverb::NodeInspectorPanel       inspectorPanel;

    std::vector<juce::String> presetMenuIds;
    std::vector<juce::String> presetMenuUserNames;
    int selectedNodeId = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EveryverbEditor)
};
