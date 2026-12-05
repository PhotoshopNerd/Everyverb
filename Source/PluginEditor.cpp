#include "PluginEditor.h"
#include <algorithm>
#include <map>

EveryverbEditor::EveryverbEditor(EveryverbAudioProcessor& processor)
    : AudioProcessorEditor(&processor),
      audioProcessor(processor),
      macroStrip(processor.getAPVTS(), processor.getMidiController()),
      modPanel(processor.getAPVTS())
{
    setLookAndFeel(&editorLookAndFeel);

    setSize(1080, 680);
    setResizable(true, true);
    setResizeLimits(880, 560, 1920, 1200);
    setWantsKeyboardFocus(true);

    // Brand Title
    brandLabel.setText("EVERYVERB", juce::dontSendNotification);
    brandLabel.setFont(juce::FontOptions(17.5f, juce::Font::bold));
    brandLabel.setColour(juce::Label::textColourId, juce::Colour(0xFF4ADEDE));
    addAndMakeVisible(brandLabel);

    // Top Action Buttons
    addNodeButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF1E293B));
    addNodeButton.onClick = [this]
    {
        addNodePicker.setVisible(!addNodePicker.isVisible());
    };
    addAndMakeVisible(addNodeButton);

    modToggleButton.setClickingTogglesState(true);
    modToggleButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF222834));
    modToggleButton.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xFFB388FF));
    modToggleButton.setColour(juce::TextButton::textColourOnId, juce::Colour(0xFF0A0E14));
    modToggleButton.onClick = [this]
    {
        modPanel.setVisible(modToggleButton.getToggleState());
        resized();
    };
    addAndMakeVisible(modToggleButton);

    macrosToggleButton.setClickingTogglesState(true);
    macrosToggleButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF222834));
    macrosToggleButton.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xFF4BE3B0));
    macrosToggleButton.setColour(juce::TextButton::textColourOnId, juce::Colour(0xFF0A0E14));
    macrosToggleButton.onClick = [this]
    {
        macroStrip.setVisible(macrosToggleButton.getToggleState());
        resized();
    };
    addAndMakeVisible(macrosToggleButton);

    // Preset Browser & Save/Init/Undo/Redo
    rebuildPresetDropdown();
    presetBox.onChange = [this]
    {
        const int sel = presetBox.getSelectedId();
        if (sel >= 100 && sel < 100 + static_cast<int>(presetMenuIds.size()))
        {
            audioProcessor.getPresetManager().loadFactoryPresetById(
                presetMenuIds[static_cast<size_t>(sel - 100)]);
            nodeMatrix.loadFromSnapshot(audioProcessor.getGraphSnapshot());
            const auto& nodes = audioProcessor.getGraphSnapshot().nodes;
            if (!nodes.empty())
            {
                selectedNodeId = nodes[0].id;
                nodeMatrix.setSelectedNodeId(selectedNodeId);
                inspectAndSyncNode(nodes[0].id, nodes[0].type, nodes[0].name, true);
            }
        }
        else if (sel >= 1000 && sel < 1000 + static_cast<int>(presetMenuUserNames.size()))
        {
            audioProcessor.getPresetManager().loadUserPreset(
                presetMenuUserNames[static_cast<size_t>(sel - 1000)]);
            nodeMatrix.loadFromSnapshot(audioProcessor.getGraphSnapshot());
        }
    };
    addAndMakeVisible(presetBox);

    savePresetButton.onClick = [this]
    {
        const auto name = "User Rig " + juce::Time::getCurrentTime().formatted("%H-%M-%S");
        if (audioProcessor.getPresetManager().saveUserPreset(name, audioProcessor.getGraphSnapshot()))
            rebuildPresetDropdown();
    };
    addAndMakeVisible(savePresetButton);

    initPresetButton.onClick = [this]
    {
        audioProcessor.getPresetManager().loadFactoryPresetById("choir_01");
        nodeMatrix.loadFromSnapshot(audioProcessor.getGraphSnapshot());
        rebuildPresetDropdown();
    };
    addAndMakeVisible(initPresetButton);

    undoButton.onClick = [this] { audioProcessor.getUndoManager().undo(); };
    redoButton.onClick = [this] { audioProcessor.getUndoManager().redo(); };
    addAndMakeVisible(undoButton);
    addAndMakeVisible(redoButton);

    // Global Knobs with Hardware LED Accent Rings
    auto setupHeaderKnob = [this](juce::Slider& s, juce::Label& l,
                                  const juce::String& text, juce::Colour accent)
    {
        s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        s.setColour(juce::Slider::rotarySliderFillColourId, accent);
        addAndMakeVisible(s);

        l.setText(text, juce::dontSendNotification);
        l.setFont(juce::FontOptions(10.0f, juce::Font::bold));
        l.setColour(juce::Label::textColourId, juce::Colour(0xFF94A3B8));
        l.setJustificationType(juce::Justification::centred);
        addAndMakeVisible(l);
    };

    setupHeaderKnob(mixSlider,      mixLabel,      "MIX",      juce::Colour(0xFF38BDF8)); // Cyan
    setupHeaderKnob(feedbackSlider, feedbackLabel, "FEEDBACK", juce::Colour(0xFFA78BFA)); // Violet
    setupHeaderKnob(duckSlider,     duckLabel,     "DUCKING",  juce::Colour(0xFFF59E0B)); // Amber
    setupHeaderKnob(outputSlider,   outputLabel,   "OUTPUT",   juce::Colour(0xFF34D399)); // Emerald

    auto& apvts = audioProcessor.getAPVTS();
    mixAtt      = std::make_unique<SliderAttachment>(apvts, Everyverb::ParamIDs::dryWetMix,      mixSlider);
    feedbackAtt = std::make_unique<SliderAttachment>(apvts, Everyverb::ParamIDs::globalFeedback, feedbackSlider);
    duckAtt     = std::make_unique<SliderAttachment>(apvts, Everyverb::ParamIDs::duckAmount,     duckSlider);
    outputAtt   = std::make_unique<SliderAttachment>(apvts, Everyverb::ParamIDs::outputGainDb,   outputSlider);

    // Collapsible 8-Macro Strip
    addChildComponent(macroStrip);
    macroStrip.onMacroMidiLearnRequested = [this](int macroIdx, const juce::String& paramId)
    {
        armMidiLearnWithBanner("Macro " + juce::String(macroIdx + 1), [this, paramId]
        {
            audioProcessor.getMidiController().armLearnForGlobalParam(paramId);
        });
    };
    macroStrip.onMacroMidiClearRequested = [this](const juce::String& paramId)
    {
        audioProcessor.getMidiController().removeMappingForGlobalParam(paramId);
        macroStrip.refreshMidiBadges();
    };
    macroStrip.onCloseRequested = [this]
    {
        macrosToggleButton.setToggleState(false, juce::dontSendNotification);
        macroStrip.setVisible(false);
        resized();
    };

    // Active MIDI Learn Banner
    addChildComponent(midiLearnBanner);
    midiLearnBanner.onCancelRequested = [this] { cancelMidiLearnAndHideBanner(); };

    audioProcessor.getMidiController().onMappingsChanged = [this]
    {
        macroStrip.refreshMidiBadges();
    };

    // Modular Canvas
    nodeMatrix.loadFromSnapshot(audioProcessor.getGraphSnapshot());
    nodeMatrix.setLevelProvider([this](int id) { return audioProcessor.getNodeOutputLevel(id); });
    nodeMatrix.setDescriptorProvider([this](int id) { return audioProcessor.getNodeDescriptors(id); });
    nodeMatrix.onNodeParamChanged = [this](int nodeId, int paramId, float val)
    {
        audioProcessor.setNodeParameter(nodeId, paramId, val);
        if (nodeId == selectedNodeId)
            syncSelectedNodeInspector();
    };
    nodeMatrix.onNodeSelected = [this](int id, Everyverb::ReverbNodeType type, const juce::String& name)
    {
        selectedNodeId = id;
        inspectAndSyncNode(id, type, name, true);
    };
    nodeMatrix.onNodeMoved = [this](int id, float x, float y)
    {
        audioProcessor.moveModularNode(id, x, y);
    };
    nodeMatrix.onNodeDeleteRequested = [this](int id)
    {
        audioProcessor.removeModularNode(id);
        nodeMatrix.loadFromSnapshot(audioProcessor.getGraphSnapshot());
        modPanel.refreshTargetsFromGraph(
            audioProcessor