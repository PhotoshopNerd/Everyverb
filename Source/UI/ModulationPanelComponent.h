#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "../State/EveryverbState.h"
#include "NodeInspectorPanel.h"
#include <array>
#include <functional>
#include <memory>
#include <vector>

namespace Everyverb
{

class ModulationPanelComponent : public juce::Component
{
public:
    static constexpr int NumRouteSlots = 4;

    std::function<void(const NodeModRoute& route)> onRouteChanged;

    explicit ModulationPanelComponent(juce::AudioProcessorValueTreeState& apvtsRef)
        : apvts(apvtsRef)
    {
        setupLfoControls();
        for (int i = 0; i < NumRouteSlots; ++i)
            setupRouteRow(i);
    }

    ~ModulationPanelComponent() override
    {
        lfo1RateAtt.reset();
        lfo1ShapeAtt.reset();
        lfo2RateAtt.reset();
        lfo2ShapeAtt.reset();
    }

    void refreshTargetsFromGraph(
        const GraphSnapshot& snap,
        std::function<std::vector<NodeInspectorPanel::ParamDescriptor>(int)> getDescs,
        const std::vector<NodeModRoute>& activeRoutes)
    {
        targetLookup.clear();

        for (int r = 0; r < NumRouteSlots; ++r)
        {
            auto& row = rows[static_cast<size_t>(r)];
            row.targetBox.clear(juce::dontSendNotification);
            row.targetBox.addItem("Target: None", 1);

            int itemId = 2;
            for (const auto& node : snap.nodes)
            {
                const auto descs = getDescs(node.id);
                for (const auto& d : descs)
                {
                    if (r == 0)
                        targetLookup.push_back({ itemId, node.id, d.paramId });

                    row.targetBox.addItem(node.name + " > " + d.label, itemId);
                    ++itemId;
                }
            }

            row.sourceBox.setSelectedId(1, juce::dontSendNotification);
            row.targetBox.setSelectedId(1, juce::dontSendNotification);
            row.depthSlider.setValue(0.0, juce::dontSendNotification);

            for (const auto& route : activeRoutes)
            {
                if (route.slotIndex == r + 1 && route.enabled)
                {
                    row.sourceBox.setSelectedId(modSourceToId(route.source), juce::dontSendNotification);
                    row.depthSlider.setValue(route.depth, juce::dontSendNotification);

                    for (const auto& entry : targetLookup)
                    {
                        if (entry.nodeId == route.targetNodeId && entry.paramId == route.targetParamId)
                        {
                            row.targetBox.setSelectedId(entry.comboId, juce::dontSendNotification);
                            break;
                        }
                    }
                }
            }
        }
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(juce::Colour(0xFF11151E));
        g.setColour(juce::Colour(0xFF283244));
        g.drawHorizontalLine(0, 0.0f, static_cast<float>(getWidth()));
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(14, 8);

        // Left: LFO 1 & LFO 2 Controls
        auto lfoArea = area.removeFromLeft(270);
        auto lfo1Row = lfoArea.removeFromTop(68);
        lfo1Label.setBounds(lfo1Row.removeFromTop(18));
        lfo1RateSlider.setBounds(lfo1Row.removeFromLeft(130));
        lfo1ShapeBox.setBounds(lfo1Row.reduced(4, 10));

        lfoArea.removeFromTop(6);
        auto lfo2Row = lfoArea.removeFromTop(68);
        lfo2Label.setBounds(lfo2Row.removeFromTop(18));
        lfo2RateSlider.setBounds(lfo2Row.removeFromLeft(130));
        lfo2ShapeBox.setBounds(lfo2Row.reduced(4, 10));

        area.removeFromLeft(14);

        // Right: 4 Modulation Routing Rows
        const int rowH = area.getHeight() / NumRouteSlots;
        for (int i = 0; i < NumRouteSlots; ++i)
        {
            auto rArea = area.removeFromTop(rowH).reduced(0, 3);
            auto& row = rows[static_cast<size_t>(i)];

            row.slotLabel.setBounds(rArea.removeFromLeft(54));
            row.sourceBox.setBounds(rArea.removeFromLeft(175));
            rArea.removeFromLeft(6);
            row.targetBox.setBounds(rArea.removeFromLeft(220));
            rArea.removeFromLeft(8);
            row.depthSlider.setBounds(rArea);
        }
    }

private:
    struct TargetEntry
    {
        int comboId = 1;
        int nodeId  = -1;
        int paramId = -1;
    };

    struct RouteRow
    {
        juce::Label    slotLabel;
        juce::ComboBox sourceBox;
        juce::ComboBox targetBox;
        juce::Slider   depthSlider;
    };

    void setupLfoControls()
    {
        lfo1Label.setText("LFO 1 (Rate / Shape)", juce::dontSendNotification);
        lfo1Label.setFont(juce::FontOptions(11.0f, juce::Font::bold));
        addAndMakeVisible(lfo1Label);

        lfo1RateSlider.setSliderStyle(juce::Slider::LinearHorizontal);
        lfo1RateSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 48, 20);
        addAndMakeVisible(lfo1RateSlider);

        lfo1ShapeBox.addItemList({ "Sine", "Triangle", "Saw Up", "Square", "S&H" }, 1);
        addAndMakeVisible(lfo1ShapeBox);

        lfo1RateAtt  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::lfo1Rate, lfo1RateSlider);
        lfo1ShapeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamIDs::lfo1Shape, lfo1ShapeBox);

        lfo2Label.setText("LFO 2 (Rate / Shape)", juce::dontSendNotification);
        lfo2Label.setFont(juce::FontOptions(11.0f, juce::Font::bold));
        addAndMakeVisible(lfo2Label);

        lfo2RateSlider.setSliderStyle(juce::Slider::LinearHorizontal);
        lfo2RateSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 48, 20);
        addAndMakeVisible(lfo2RateSlider);

        lfo2ShapeBox.addItemList({ "Sine", "Triangle", "Saw Up", "Square", "S&H" }, 1);
        addAndMakeVisible(lfo2ShapeBox);

        lfo2RateAtt  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::lfo2Rate, lfo2RateSlider);
        lfo2ShapeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamIDs::lfo2Shape, lfo2ShapeBox);
    }

    void setupRouteRow(int idx)
    {
        auto& row = rows[static_cast<size_t>(idx)];
        row.slotLabel.setText("Mod " + juce::String(idx + 1), juce::dontSendNotification);
        row.slotLabel.setFont(juce::FontOptions(11.0f, juce::Font::bold));
        addAndMakeVisible(row.slotLabel);

        auto* srcMenu = row.sourceBox.getRootMenu();
        srcMenu->addItem(1, "Off");

        srcMenu->addSeparator();
        srcMenu->addSectionHeader("LFO & ENVELOPE");
        srcMenu->addItem(2, "LFO 1");
        srcMenu->addItem(3, "LFO 2");
        srcMenu->addItem(4, "Input Env");
        srcMenu->addItem(5, "Sidechain Env");

        srcMenu->addSeparator();
        srcMenu->addSectionHeader("MIDI PERFORMANCE");
        srcMenu->addItem(10, "Mod Wheel (CC 1)");
        srcMenu->addItem(11, "Pitch Bend");
        srcMenu->addItem(12, "Aftertouch");
        srcMenu->addItem(13, "Note Velocity");

        juce::PopupMenu macroMenu;
        for (int m = 0; m < 8; ++m)
            macroMenu.addItem(20 + m, "Macro " + juce::String(m + 1));
        srcMenu->addSeparator();
        srcMenu->addSubMenu("DAW Macros (1-8)", macroMenu);

        row.sourceBox.setSelectedId(1, juce::dontSendNotification);
        row.sourceBox.onChange = [this, idx] { emitRouteUpdate(idx); };
        addAndMakeVisible(row.sourceBox);

        row.targetBox.addItem("Target: None", 1);
        row.targetBox.setSelectedId(1, juce::dontSendNotification);
        row.targetBox.onChange = [this, idx] { emitRouteUpdate(idx); };
        addAndMakeVisible(row.targetBox);

        row.depthSlider.setSliderStyle(juce::Slider::LinearHorizontal);
        row.depthSlider.setRange(-1.0, 1.0, 0.01);
        row.depthSlider.setValue(0.0, juce::dontSendNotification);
        row.depthSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 46, 20);
        row.depthSlider.onValueChange = [this, idx] { emitRouteUpdate(idx); };
        addAndMakeVisible(row.depthSlider);
    }

    void emitRouteUpdate(int idx)
    {
        if (!onRouteChanged)
            return;

        const auto& row = rows[static_cast<size_t>(idx)];
        NodeModRoute route;
        route.slotIndex = idx + 1;
        route.source    = idToModSource(row.sourceBox.getSelectedId());
        route.depth     = static_cast<float>(row.depthSlider.getValue());

        const int tId = row.targetBox.getSelectedId();
        for (const auto& entry : targetLookup)
        {
            if (entry.comboId == tId)
            {
                route.targetNodeId  = entry.nodeId;
                route.targetParamId = entry.paramId;
                break;
            }
        }

        route.enabled = (route.source != ModSource::None && route.targetNodeId >= 0);
        onRouteChanged(route);
    }

    static ModSource idToModSource(int itemId) noexcept
    {
        if (itemId >= 20 && itemId <= 27)
            return static_cast<ModSource>(static_cast<int>(ModSource::Macro1) + (itemId - 20));

        switch (itemId)
        {
            case 2:  return ModSource::LFO1;
            case 3:  return ModSource::LFO2;
            case 4:  return ModSource::EnvFollowerDry;
            case 5:  return ModSource::EnvFollowerSidechain;
            case 10: return ModSource::MidiModWheel;
            case 11: return ModSource::MidiPitchBend;
            case 12: return ModSource::MidiAftertouch;
            case 13: return ModSource::MidiVelocity;
            default: return ModSource::None;
        }
    }

    static int modSourceToId(ModSource src) noexcept
    {
        const int raw = static_cast<int>(src);
        const int macro1Raw = static_cast<int>(ModSource::Macro1);
        const int macro8Raw = static_cast<int>(ModSource::Macro8);
        if (raw >= macro1Raw && raw <= macro8Raw)
            return 20 + (raw - macro1Raw);

        switch (src)
        {
            case ModSource::LFO1:                 return 2;
            case ModSource::LFO2:                 return 3;
            case ModSource::EnvFollowerDry:       return 4;
            case ModSource::EnvFollowerSidechain: return 5;
            case ModSource::MidiModWheel:         return 10;
            case ModSource::MidiPitchBend:        return 11;
            case ModSource::MidiAftertouch:       return 12;
            case ModSource::MidiVelocity:         return 13;
            default:                              return 1;
        }
    }

    juce::AudioProcessorValueTreeState& apvts;

    juce::Label    lfo1Label, lfo2Label;
    juce::Slider   lfo1RateSlider, lfo2RateSlider;
    juce::ComboBox lfo1ShapeBox, lfo2ShapeBox;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>   lfo1RateAtt, lfo2RateAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> lfo1ShapeAtt, lfo2ShapeAtt;

    std::array<RouteRow, NumRouteSlots> rows;
    std::vector<TargetEntry>            targetLookup;
};

} // namespace Everyverb
