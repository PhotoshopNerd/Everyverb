#include "PluginEditor.h"
#include <algorithm>
#include <map>

EveryverbEditor::EveryverbEditor(EveryverbAudioProcessor& processor)
    : AudioProcessorEditor(&processor),
      audioProcessor(processor),
      macroStrip(processor.getAPVTS(), processor.getMidiController()),
      modPanel(processor.getAPVTS())
{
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

    // Global Knobs
    auto setupHeaderKnob = [this](juce::Slider& s, juce::Label& l, const juce::String& text)
    {
        s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        addAndMakeVisible(s);

        l.setText(text, juce::dontSendNotification);
        l.setFont(juce::FontOptions(10.0f, juce::Font::bold));
        l.setJustificationType(juce::Justification::centred);
        addAndMakeVisible(l);
    };

    setupHeaderKnob(mixSlider,      mixLabel,      "Mix");
    setupHeaderKnob(feedbackSlider, feedbackLabel, "Feedback");
    setupHeaderKnob(duckSlider,     duckLabel,     "Ducking");
    setupHeaderKnob(outputSlider,   outputLabel,   "Output");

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
            audioProcessor.getGraphSnapshot(),
            [this](int nid) { return audioProcessor.getNodeDescriptors(nid); },
            audioProcessor.getActiveModRoutes());
    };
    nodeMatrix.onCableConnectRequested = [this](int fromId, int toId)
    {
        const bool ok = audioProcessor.connectModularNodes(fromId, toId);
        if (ok)
            nodeMatrix.loadFromSnapshot(audioProcessor.getGraphSnapshot());
        return ok;
    };
    nodeMatrix.onCableDisconnectRequested = [this](int fromId, int toId)
    {
        audioProcessor.disconnectModularNodes(fromId, toId);
        nodeMatrix.loadFromSnapshot(audioProcessor.getGraphSnapshot());
    };
    nodeMatrix.onEscapePressed = [this]
    {
        cancelMidiLearnAndHideBanner();
        if (addNodePicker.isVisible())
            addNodePicker.setVisible(false);
    };
    addAndMakeVisible(nodeMatrix);

    // Add Node Picker Drawer
    addChildComponent(addNodePicker);
    addNodePicker.onNodeChosen = [this](Everyverb::ReverbNodeType type, const juce::String& name)
    {
        const int newId = audioProcessor.addModularNode(type, name, 320.0f, 160.0f);
        nodeMatrix.loadFromSnapshot(audioProcessor.getGraphSnapshot());
        selectedNodeId = newId;
        nodeMatrix.setSelectedNodeId(newId);
        inspectAndSyncNode(newId, type, name, true);
        modPanel.refreshTargetsFromGraph(
            audioProcessor.getGraphSnapshot(),
            [this](int nid) { return audioProcessor.getNodeDescriptors(nid); },
            audioProcessor.getActiveModRoutes());
        addNodePicker.setVisible(false);
    };
    addNodePicker.onCloseRequested = [this] { addNodePicker.setVisible(false); };

    // Collapsible Modulation Drawer
    addChildComponent(modPanel);
    modPanel.onRouteChanged = [this](const Everyverb::NodeModRoute& route)
    {
        audioProcessor.setNodeModRoute(route);
    };
    modPanel.refreshTargetsFromGraph(
        audioProcessor.getGraphSnapshot(),
        [this](int nid) { return audioProcessor.getNodeDescriptors(nid); },
        audioProcessor.getActiveModRoutes());

    // Bottom Node Inspector Panel
    inspectorPanel.onNodeParamChanged = [this](int nodeId, int paramId, float val)
    {
        audioProcessor.setNodeParameter(nodeId, paramId, val);
        nodeMatrix.updateNodeParameterValue(nodeId, paramId, val);
    };
    inspectorPanel.onStepGateChanged = [this](int nodeId, int stepIdx, float gate)
    {
        audioProcessor.setStepVerbGate(nodeId, stepIdx, gate);
    };
    inspectorPanel.onStepPitchChanged = [this](int nodeId, int stepIdx, float st)
    {
        audioProcessor.setStepVerbSemitones(nodeId, stepIdx, st);
    };
    inspectorPanel.onCycleNodePreset = [this](int nodeId, int delta)
    {
        for (const auto& n : audioProcessor.getGraphSnapshot().nodes)
        {
            if (n.id == nodeId)
            {
                const auto enginePresets = Everyverb::FactoryPresetBank::getInstance().getPresetsForEngine(n.type);
                if (!enginePresets.empty())
                {
                    const int idx = std::max(0, (delta > 0 ? 1 : static_cast<int>(enginePresets.size()) - 1));
                    audioProcessor.getPresetManager().loadFactoryPresetById(enginePresets[static_cast<size_t>(idx)]->id);
                    nodeMatrix.loadFromSnapshot(audioProcessor.getGraphSnapshot());
                    syncSelectedNodeInspector();
                }
                break;
            }
        }
    };
    inspectorPanel.onMidiLearnRequested = [this](int nodeId, int paramId)
    {
        juce::String targetLabel = "Node Parameter";
        for (const auto& n : audioProcessor.getGraphSnapshot().nodes)
            if (n.id == nodeId)
            {
                for (const auto& d : audioProcessor.getNodeDescriptors(nodeId))
                    if (d.paramId == paramId)
                    {
                        targetLabel = n.name + " > " + d.label;
                        break;
                    }
                break;
            }

        armMidiLearnWithBanner(targetLabel, [this, nodeId, paramId]
        {
            audioProcessor.getMidiController().armLearnForNodeParam(nodeId, paramId);
        });
    };
    inspectorPanel.onMidiClearRequested = [this](int nodeId, int paramId)
    {
        audioProcessor.getMidiController().removeMappingForNodeParam(nodeId, paramId);
    };
    inspectorPanel.getMidiMappingLabel = [this](int nodeId, int paramId) -> juce::String
    {
        if (const auto* m = audioProcessor.getMidiController().findMappingForNodeParam(nodeId, paramId))
            return "CC " + juce::String(m->ccNumber);
        return {};
    };
    inspectorPanel.onAssignToMacroRequested = [this](int nodeId, int paramId, int macroIdx)
    {
        int chosenSlot = 4;
        const auto& routes = audioProcessor.getActiveModRoutes();
        for (int s = 1; s <= Everyverb::ModulationPanelComponent::NumRouteSlots; ++s)
        {
            const bool inUse = std::any_of(routes.begin(), routes.end(), [s](const auto& r)
            {
                return r.slotIndex == s && r.enabled && r.source != Everyverb::ModSource::None;
            });
            if (!inUse)
            {
                chosenSlot = s;
                break;
            }
        }

        Everyverb::NodeModRoute route;
        route.slotIndex     = chosenSlot;
        route.source        = static_cast<Everyverb::ModSource>(
            static_cast<int>(Everyverb::ModSource::Macro1) + macroIdx);
        route.targetNodeId  = nodeId;
        route.targetParamId = paramId;
        route.depth         = 1.0f;
        route.enabled       = true;

        audioProcessor.setNodeModRoute(route);

        macrosToggleButton.setToggleState(true, juce::dontSendNotification);
        macroStrip.setVisible(true);
        modToggleButton.setToggleState(true, juce::dontSendNotification);
        modPanel.setVisible(true);

        modPanel.refreshTargetsFromGraph(
            audioProcessor.getGraphSnapshot(),
            [this](int id) { return audioProcessor.getNodeDescriptors(id); },
            audioProcessor.getActiveModRoutes());
        resized();
    };
    addAndMakeVisible(inspectorPanel);

    // Inspect first node on startup
    const auto& initialNodes = audioProcessor.getGraphSnapshot().nodes;
    if (!initialNodes.empty())
    {
        selectedNodeId = initialNodes[0].id;
        nodeMatrix.setSelectedNodeId(selectedNodeId);
        inspectAndSyncNode(initialNodes[0].id, initialNodes[0].type, initialNodes[0].name, true);
    }

    startTimerHz(20);
}

EveryverbEditor::~EveryverbEditor()
{
    stopTimer();
    mixAtt.reset();
    feedbackAtt.reset();
    duckAtt.reset();
    outputAtt.reset();
}

void EveryverbEditor::rebuildPresetDropdown()
{
    presetBox.clear(juce::dontSendNotification);
    presetMenuIds.clear();
    presetMenuUserNames.clear();

    auto* rootMenu = presetBox.getRootMenu();
    if (rootMenu == nullptr)
        return;

    const auto& allFactory = Everyverb::FactoryPresetBank::getInstance().getAllPresets();
    std::vector<juce::String> categoryOrder;
    std::map<juce::String, juce::PopupMenu> categoryMenus;

    int idCounter = 100;
    for (const auto& entry : allFactory)
    {
        if (categoryMenus.find(entry.category) == categoryMenus.end())
            categoryOrder.push_back(entry.category);

        categoryMenus[entry.category].addItem(idCounter, entry.name + " [" + entry.eraTag + "]");
        presetMenuIds.push_back(entry.id);
        ++idCounter;
    }

    for (const auto& cat : categoryOrder)
        rootMenu->addSubMenu(cat, categoryMenus[cat]);

    const auto userNames = audioProcessor.getPresetManager().getUserPresetNames();
    if (!userNames.isEmpty())
    {
        rootMenu->addSeparator();
        juce::PopupMenu userMenu;
        int userId = 1000;
        for (const auto& u : userNames)
        {
            userMenu.addItem(userId++, u);
            presetMenuUserNames.push_back(u);
        }
        rootMenu->addSubMenu("User Presets", userMenu);
    }

    presetBox.setText(audioProcessor.getPresetManager().getCurrentPresetName(), juce::dontSendNotification);
}

void EveryverbEditor::inspectAndSyncNode(int nodeId,
                                         Everyverb::ReverbNodeType type,
                                         const juce::String& name,
                                         bool syncStepGrid)
{
    inspectorPanel.setSelectedNode(nodeId, type, name, audioProcessor.getNodeDescriptors(nodeId));

    if (syncStepGrid && type == Everyverb::ReverbNodeType::StepVerb)
    {
        std::array<float, Everyverb::StepVerbNode::NumSteps> gates {};
        std::array<float, Everyverb::StepVerbNode::NumSteps> semis {};
        if (audioProcessor.getStepVerbPattern(nodeId, gates, semis))
            inspectorPanel.setStepVerbPattern(gates, semis);
    }
}

void EveryverbEditor::syncSelectedNodeInspector()
{
    if (selectedNodeId < 0)
        return;

    for (const auto& n : audioProcessor.getGraphSnapshot().nodes)
    {
        if (n.id == selectedNodeId)
        {
            inspectAndSyncNode(n.id, n.type, n.name, true);
            break;
        }
    }
}

void EveryverbEditor::armMidiLearnWithBanner(const juce::String& targetLabel,
                                             std::function<void()> armAction)
{
    if (armAction)
        armAction();

    midiLearnBanner.showTarget(targetLabel);
    resized();
}

void EveryverbEditor::cancelMidiLearnAndHideBanner()
{
    audioProcessor.getMidiController().cancelLearn();
    if (midiLearnBanner.isVisible())
    {
        midiLearnBanner.setVisible(false);
        resized();
    }
}

void EveryverbEditor::timerCallback()
{
    if (midiLearnBanner.isVisible() && !audioProcessor.getMidiController().isLearnArmed())
    {
        midiLearnBanner.setVisible(false);
        macroStrip.refreshMidiBadges();
        resized();
    }

    if (selectedNodeId >= 0)
    {
        const int activeStep = audioProcessor.getStepVerbActiveStep(selectedNodeId);
        if (activeStep >= 0)
            inspectorPanel.setStepVerbPlayhead(activeStep);
    }
}

bool EveryverbEditor::keyPressed(const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey)
    {
        cancelMidiLearnAndHideBanner();
        if (addNodePicker.isVisible())
            addNodePicker.setVisible(false);
        return true;
    }

    if (key.getModifiers().isCommandDown())
    {
        if (key.getTextCharacter() == 'z' || key.getTextCharacter() == 'Z')
        {
            if (key.getModifiers().isShiftDown())
                audioProcessor.getUndoManager().redo();
            else
                audioProcessor.getUndoManager().undo();
            return true;
        }
    }

    return nodeMatrix.keyPressed(key);
}

void EveryverbEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xFF0E121A));
    g.setColour(juce::Colour(0xFF222A38));
    g.drawHorizontalLine(57, 0.0f, static_cast<float>(getWidth()));
}

void EveryverbEditor::resized()
{
    auto area = getLocalBounds();

    // 1. Top Header Bar (58 px)
    auto header = area.removeFromTop(58).reduced(14, 6);
    brandLabel.setBounds(header.removeFromLeft(118));

    addNodeButton.setBounds(header.removeFromLeft(108).reduced(0, 8));
    header.removeFromLeft(6);

    modToggleButton.setBounds(header.removeFromLeft(88).reduced(0, 8));
    header.removeFromLeft(6);

    macrosToggleButton.setBounds(header.removeFromLeft(66).reduced(0, 8));
    header.removeFromLeft(8);

    presetBox.setBounds(header.removeFromLeft(170).reduced(0, 8));
    header.removeFromLeft(6);
    savePresetButton.setBounds(header.removeFromLeft(44).reduced(0, 8));
    header.removeFromLeft(4);
    initPresetButton.setBounds(header.removeFromLeft(38).reduced(0, 8));
    header.removeFromLeft(4);
    undoButton.setBounds(header.removeFromLeft(42).reduced(0, 8));
    header.removeFromLeft(4);
    redoButton.setBounds(header.removeFromLeft(42).reduced(0, 8));

    auto layoutHeaderKnob = [&header](juce::Slider& s, juce::Label& l)
    {
        auto slot = header.removeFromRight(56);
        l.setBounds(slot.removeFromBottom(14));
        s.setBounds(slot);
    };

    layoutHeaderKnob(outputSlider,   outputLabel);
    layoutHeaderKnob(duckSlider,     duckLabel);
    layoutHeaderKnob(feedbackSlider, feedbackLabel);
    layoutHeaderKnob(mixSlider,      mixLabel);

    // 2. Optional Collapsible 8-Macro Strip (84 px)
    if (macroStrip.isVisible())
        macroStrip.setBounds(area.removeFromTop(84));

    // 3. Optional Active MIDI Learn Status Banner (32 px)
    if (midiLearnBanner.isVisible())
        midiLearnBanner.setBounds(area.removeFromTop(32));

    // 4. Bottom Themed Inspector Panel (168 px)
    inspectorPanel.setBounds(area.removeFromBottom(168));

    // 5. Optional Collapsible Modulation Drawer (172 px)
    if (modPanel.isVisible())
        modPanel.setBounds(area.removeFromBottom(172));

    // 6. Center Modular Canvas
    nodeMatrix.setBounds(area);

    // 7. Left Overlay Drawer for AddNodePickerComponent
    addNodePicker.setBounds(area.withWidth(290));
}
