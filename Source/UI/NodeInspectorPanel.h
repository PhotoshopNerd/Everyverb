#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "NodeThemeLookAndFeel.h"
#include "StepSequencerGridComponent.h"
#include <functional>
#include <memory>
#include <vector>

namespace Everyverb
{

class NodeInspectorPanel : public juce::Component
{
public:
    struct ParamDescriptor
    {
        int                                paramId         = 0;
        juce::String                       label;
        float                              normalizedValue = 0.5f;
        std::function<juce::String(float)> formatter;
    };

    std::function<void(int nodeId, int paramId, float newValue)>     onNodeParamChanged;
    std::function<void(int nodeId, int stepIndex, float gate)>       onStepGateChanged;
    std::function<void(int nodeId, int stepIndex, float semitones)>  onStepPitchChanged;
    std::function<void(int nodeId, int delta)>                       onCycleNodePreset;

    std::function<void(int nodeId, int paramId)>                     onMidiLearnRequested;
    std::function<void(int nodeId, int paramId)>                     onMidiClearRequested;
    std::function<juce::String(int nodeId, int paramId)>             getMidiMappingLabel;
    std::function<void(int nodeId, int paramId, int macroIdx)>       onAssignToMacroRequested;

    NodeInspectorPanel()
    {
        setLookAndFeel(&themeLookAndFeel);

        titleLabel.setFont(juce::FontOptions(14.0f, juce::Font::bold));
        titleLabel.setText("No Node Selected (Click a Reverb Block)", juce::dontSendNotification);
        addAndMakeVisible(titleLabel);

        badgeLabel.setFont(juce::FontOptions(10.5f, juce::Font::bold));
        badgeLabel.setJustificationType(juce::Justification::centred);
        addAndMakeVisible(badgeLabel);

        prevPresetBtn.setButtonText("<");
        prevPresetBtn.setTooltip("Previous Engine Preset");
        prevPresetBtn.onClick = [this]
        {
            if (currentNodeId >= 0 && onCycleNodePreset)
                onCycleNodePreset(currentNodeId, -1);
        };
        addChildComponent(prevPresetBtn);

        nextPresetBtn.setButtonText(">");
        nextPresetBtn.setTooltip("Next Engine Preset");
        nextPresetBtn.onClick = [this]
        {
            if (currentNodeId >= 0 && onCycleNodePreset)
                onCycleNodePreset(currentNodeId, +1);
        };
        addChildComponent(nextPresetBtn);

        stepGrid.onGateChanged = [this](int stepIdx, float g)
        {
            if (currentNodeId >= 0 && onStepGateChanged)
                onStepGateChanged(currentNodeId, stepIdx, g);
        };
        stepGrid.onPitchChanged = [this](int stepIdx, float st)
        {
            if (currentNodeId >= 0 && onStepPitchChanged)
                onStepPitchChanged(currentNodeId, stepIdx, st);
        };
        addChildComponent(stepGrid);
    }

    ~NodeInspectorPanel() override
    {
        setLookAndFeel(nullptr);
    }

    void setSelectedNode(int nodeId,
                         ReverbNodeType type,
                         const juce::String& nodeName,
                         const std::vector<ParamDescriptor>& params)
    {
        currentNodeId   = nodeId;
        currentNodeType = type;

        const auto theme = getThemeForNodeType(type);
        themeLookAndFeel.setTheme(theme);

        titleLabel.setText(nodeName, juce::dontSendNotification);
        titleLabel.setColour(juce::Label::textColourId, juce::Colours::white);

        badgeLabel.setText(getThemeBadgeText(theme), juce::dontSendNotification);
        badgeLabel.setColour(juce::Label::textColourId, themeLookAndFeel.getAccentColour());

        const bool hasEnginePresets = (type == ReverbNodeType::ChoirVerb
                                    || type == ReverbNodeType::OttVerb
                                    || type == ReverbNodeType::OrbitVerb
                                    || type == ReverbNodeType::StepVerb);
        prevPresetBtn.setVisible(hasEnginePresets);
        nextPresetBtn.setVisible(hasEnginePresets);

        stepGrid.setVisible(type == ReverbNodeType::StepVerb);

        rebuildKnobs(params);
        resized();
        repaint();
    }

    void setStepVerbPattern(const std::array<float, StepVerbNode::NumSteps>& gates,
                            const std::array<float, StepVerbNode::NumSteps>& semitones)
    {
        stepGrid.setPattern(gates, semitones);
    }

    void setStepVerbPlayhead(int stepIndex)
    {
        stepGrid.setPlayheadStep(stepIndex);
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(themeLookAndFeel.getCardBgColour());
        g.setColour(themeLookAndFeel.getAccentColour().withAlpha(0.35f));
        g.drawHorizontalLine(0, 0.0f, static_cast<float>(getWidth()));
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(14, 8);

        auto topBar = area.removeFromTop(26);
        badgeLabel.setBounds(topBar.removeFromLeft(78));
        topBar.removeFromLeft(6);
        titleLabel.setBounds(topBar.removeFromLeft(240));

        if (prevPresetBtn.isVisible())
        {
            prevPresetBtn.setBounds(topBar.removeFromLeft(28));
            topBar.removeFromLeft(4);
            nextPresetBtn.setBounds(topBar.removeFromLeft(28));
        }

        area.removeFromTop(6);

        if (stepGrid.isVisible())
            stepGrid.setBounds(area.removeFromRight(juce::jmin(420, area.getWidth() / 2)));

        if (!knobs.empty())
        {
            const int knobW = juce::jmin(110, area.getWidth() / static_cast<int>(knobs.size()));
            for (auto& k : knobs)
            {
                auto cell = area.removeFromLeft(knobW).reduced(4, 0);
                k->nameLabel.setBounds(cell.removeFromBottom(18));
                k->slider.setBounds(cell);
            }
        }
    }

private:
    struct KnobControl : public juce::MouseListener
    {
        juce::Slider                       slider;
        juce::Label                        nameLabel;
        juce::String                       baseLabel;
        int                                paramId    = 0;
        bool                               isDragging = false;
        std::function<juce::String(float)> formatter;
        std::function<void(int paramId)>   onRightClick;

        void mouseDown(const juce::MouseEvent& e) override
        {
            if (e.mods.isPopupMenu() && onRightClick)
                onRightClick(paramId);
        }

        juce::String formatCurrentValue() const
        {
            const float val = static_cast<float>(slider.getValue());
            if (formatter)
                return formatter(val);
            return juce::String(juce::roundToInt(val * 100.0f)) + "%";
        }
    };

    void rebuildKnobs(const std::vector<ParamDescriptor>& params)
    {
        knobs.clear();

        for (const auto& desc : params)
        {
            auto ctrl = std::make_unique<KnobControl>();
            auto* rawCtrl = ctrl.get();

            rawCtrl->baseLabel = desc.label;
            rawCtrl->paramId   = desc.paramId;
            rawCtrl->formatter = desc.formatter;

            rawCtrl->slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
            rawCtrl->slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
            rawCtrl->slider.setRange(0.0, 1.0, 0.001);
            rawCtrl->slider.setValue(desc.normalizedValue, juce::dontSendNotification);
            rawCtrl->slider.addMouseListener(rawCtrl, false);

            rawCtrl->slider.onDragStart = [rawCtrl]
            {
                rawCtrl->isDragging = true;
                rawCtrl->nameLabel.setText(rawCtrl->formatCurrentValue(), juce::dontSendNotification);
                rawCtrl->nameLabel.setColour(juce::Label::textColourId, juce::Colours::white);
            };

            rawCtrl->slider.onValueChange = [this, rawCtrl, pid = desc.paramId]
            {
                if (rawCtrl->isDragging)
                    rawCtrl->nameLabel.setText(rawCtrl->formatCurrentValue(), juce::dontSendNotification);

                if (currentNodeId >= 0 && onNodeParamChanged)
                    onNodeParamChanged(currentNodeId, pid, static_cast<float>(rawCtrl->slider.getValue()));
            };

            rawCtrl->slider.onDragEnd = [rawCtrl]
            {
                rawCtrl->isDragging = false;
                rawCtrl->nameLabel.setText(rawCtrl->baseLabel, juce::dontSendNotification);
                rawCtrl->nameLabel.setColour(juce::Label::textColourId, juce::Colour(0xFFCDD6E4));
            };

            rawCtrl->onRightClick = [this](int pid)
            {
                if (currentNodeId < 0)
                    return;

                juce::PopupMenu menu;
                const auto existingCC = getMidiMappingLabel ? getMidiMappingLabel(currentNodeId, pid) : juce::String();

                menu.addItem(1, existingCC.isEmpty()
                                    ? "MIDI Learn (Move Hardware CC...)"
                                    : "Re-Learn MIDI CC (" + existingCC + ")");

                if (existingCC.isNotEmpty())
                    menu.addItem(2, "Clear " + existingCC);

                juce::PopupMenu macroSub;
                for (int m = 0; m < 8; ++m)
                    macroSub.addItem(10 + m, "Macro " + juce::String(m + 1) + " (DAW Automation)");

                menu.addSeparator();
                menu.addSubMenu("Assign to DAW Macro", macroSub);

                const int targetNode = currentNodeId;
                menu.showMenuAsync(juce::PopupMenu::Options(), [this, targetNode, pid](int choice)
                {
                    if (choice == 1 && onMidiLearnRequested)
                        onMidiLearnRequested(targetNode, pid);
                    else if (choice == 2 && onMidiClearRequested)
                        onMidiClearRequested(targetNode, pid);
                    else if (choice >= 10 && choice < 18 && onAssignToMacroRequested)
                        onAssignToMacroRequested(targetNode, pid, choice - 10);
                });
            };

            addAndMakeVisible(rawCtrl->slider);

            rawCtrl->nameLabel.setText(desc.label, juce::dontSendNotification);
            rawCtrl->nameLabel.setFont(juce::FontOptions(11.5f, juce::Font::bold));
            rawCtrl->nameLabel.setJustificationType(juce::Justification::centred);
            rawCtrl->nameLabel.setColour(juce::Label::textColourId, juce::Colour(0xFFCDD6E4));
            addAndMakeVisible(rawCtrl->nameLabel);

            knobs.push_back(std::move(ctrl));
        }
    }

    NodeThemeLookAndFeel themeLookAndFeel;
    juce::Label          titleLabel;
    juce::Label          badgeLabel;
    juce::TextButton     prevPresetBtn;
    juce::TextButton     nextPresetBtn;

    StepSequencerGridComponent                stepGrid;
    std::vector<std::unique_ptr<KnobControl>> knobs;

    int            currentNodeId   = -1;
    ReverbNodeType currentNodeType = ReverbNodeType::Hall;
};

} // namespace Everyverb
