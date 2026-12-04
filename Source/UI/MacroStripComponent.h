#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "../State/EveryverbState.h"
#include "../State/MidiControlManager.h"
#include <array>
#include <functional>
#include <memory>

namespace Everyverb
{

class MacroStripComponent : public juce::Component
{
public:
    static constexpr int NumMacros = 8;

    std::function<void(int macroIndex, const juce::String& paramId)> onMacroMidiLearnRequested;
    std::function<void(const juce::String& paramId)>                 onMacroMidiClearRequested;
    std::function<void()>                                            onCloseRequested;

    MacroStripComponent(juce::AudioProcessorValueTreeState& apvtsState,
                        MidiControlManager& midiCtrl)
        : apvts(apvtsState),
          midiController(midiCtrl)
    {
        titleLabel.setText("DAW MACROS", juce::dontSendNotification);
        titleLabel.setFont(juce::FontOptions(11.5f, juce::Font::bold));
        titleLabel.setColour(juce::Label::textColourId, juce::Colour(0xFF4BE3B0));
        addAndMakeVisible(titleLabel);

        subtitleLabel.setText("Automatable & CC-Mappable", juce::dontSendNotification);
        subtitleLabel.setFont(juce::FontOptions(10.0f));
        subtitleLabel.setColour(juce::Label::textColourId, juce::Colour(0xFF7D899C));
        addAndMakeVisible(subtitleLabel);

        hideButton.setButtonText("Hide");
        hideButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF222834));
        hideButton.onClick = [this]
        {
            if (onCloseRequested)
                onCloseRequested();
        };
        addAndMakeVisible(hideButton);

        for (int i = 0; i < NumMacros; ++i)
            setupMacroSlot(i);

        refreshMidiBadges();
    }

    ~MacroStripComponent() override
    {
        for (auto& att : attachments)
            att.reset();
    }

    void refreshMidiBadges()
    {
        for (int i = 0; i < NumMacros; ++i)
        {
            const juce::String paramId = ParamIDs::allMacros[static_cast<size_t>(i)];
            const auto* mapping = midiController.findMappingForGlobalParam(paramId);

            auto& slot = slots[static_cast<size_t>(i)];
            if (mapping != nullptr)
            {
                const juce::String chStr = (mapping->midiChannel == 0)
                                               ? ""
                                               : (" Ch" + juce::String(mapping->midiChannel));
                slot.ccBadgeText = "CC " + juce::String(mapping->ccNumber) + chStr;
                slot.slider.setTooltip("Macro " + juce::String(i + 1) + " (" + slot.ccBadgeText + ")");
            }
            else
            {
                slot.ccBadgeText.clear();
                slot.slider.setTooltip("Macro " + juce::String(i + 1) + " — Right-click for MIDI Learn");
            }
        }
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(juce::Colour(0xFF12161F));

        g.setColour(juce::Colour(0xFF263040));
        g.drawHorizontalLine(getHeight() - 1, 0.0f, static_cast<float>(getWidth()));

        for (int i = 0; i < NumMacros; ++i)
        {
            const auto& slot = slots[static_cast<size_t>(i)];
            if (slot.cardBounds.isEmpty())
                continue;

            g.setColour(juce::Colour(0xFF181E29));
            g.fillRoundedRectangle(slot.cardBounds.toFloat(), 6.0f);

            g.setColour(slot.ccBadgeText.isNotEmpty()
                            ? juce::Colour(0xFF4BE3B0).withAlpha(0.45f)
                            : juce::Colour(0xFF252E3D));
            g.drawRoundedRectangle(slot.cardBounds.toFloat(), 6.0f, 1.0f);

            if (slot.ccBadgeText.isNotEmpty())
            {
                auto badgeArea = slot.cardBounds.withHeight(14).reduced(4, 1);
                g.setColour(juce::Colour(0xFF4BE3B0));
                g.setFont(juce::FontOptions(9.0f, juce::Font::bold));
                g.drawText(slot.ccBadgeText, badgeArea, juce::Justification::centredRight, false);
            }
        }
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(12, 6);

        auto leftCol = area.removeFromLeft(134);
        titleLabel.setBounds(leftCol.removeFromTop(20));
        subtitleLabel.setBounds(leftCol.removeFromTop(16));
        leftCol.removeFromTop(4);
        hideButton.setBounds(leftCol.removeFromTop(22).withWidth(56));

        area.removeFromLeft(8);

        const int slotWidth = area.getWidth() / NumMacros;
        for (int i = 0; i < NumMacros; ++i)
        {
            auto cell = area.removeFromLeft(slotWidth).reduced(3, 0);
            auto& slot = slots[static_cast<size_t>(i)];
            slot.cardBounds = cell;

            auto inner = cell.reduced(4, 2);
            slot.label.setBounds(inner.removeFromBottom(16));
            slot.slider.setBounds(inner);
        }
    }

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;

    struct MacroSlot : public juce::MouseListener
    {
        juce::Slider          slider;
        juce::Label           label;
        juce::String          defaultText;
        juce::String          ccBadgeText;
        juce::Rectangle<int>  cardBounds;
        bool                  isDragging = false;
        std::function<void()> onRightClick;

        void mouseDown(const juce::MouseEvent& e) override
        {
            if (e.mods.isPopupMenu() && onRightClick)
                onRightClick();
        }
    };

    void setupMacroSlot(int index)
    {
        auto& slot = slots[static_cast<size_t>(index)];
        const juce::String paramId = ParamIDs::allMacros[static_cast<size_t>(index)];
        slot.defaultText = "Macro " + juce::String(index + 1);

        slot.slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        slot.slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        slot.slider.setDoubleClickReturnValue(true, 0.0);
        slot.slider.setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xFF4BE3B0));
        slot.slider.setColour(juce::Slider::thumbColourId, juce::Colours::white);
        slot.slider.addMouseListener(&slot, false);

        slot.slider.onDragStart = [&slot]
        {
            slot.isDragging = true;
            const int pct = juce::roundToInt(slot.slider.getValue() * 100.0);
            slot.label.setText(juce::String(pct) + "%", juce::dontSendNotification);
            slot.label.setColour(juce::Label::textColourId, juce::Colour(0xFF4BE3B0));
        };

        slot.slider.onValueChange = [&slot]
        {
            if (slot.isDragging)
            {
                const int pct = juce::roundToInt(slot.slider.getValue() * 100.0);
                slot.label.setText(juce::String(pct) + "%", juce::dontSendNotification);
            }
        };

        slot.slider.onDragEnd = [&slot]
        {
            slot.isDragging = false;
            slot.label.setText(slot.defaultText, juce::dontSendNotification);
            slot.label.setColour(juce::Label::textColourId, juce::Colour(0xFFC4D0E0));
        };

        slot.onRightClick = [this, index, paramId]
        {
            const auto* existing = midiController.findMappingForGlobalParam(paramId);

            juce::PopupMenu menu;
            menu.addItem(1, existing == nullptr
                                ? "MIDI Learn (Move Hardware CC...)"
                                : "Re-Learn MIDI CC (CC " + juce::String(existing->ccNumber) + ")");
            if (existing != nullptr)
                menu.addItem(2, "Clear MIDI CC " + juce::String(existing->ccNumber));

            menu.showMenuAsync(juce::PopupMenu::Options(), [this, index, paramId](int choice)
            {
                if (choice == 1 && onMacroMidiLearnRequested)
                    onMacroMidiLearnRequested(index, paramId);
                else if (choice == 2 && onMacroMidiClearRequested)
                    onMacroMidiClearRequested(paramId);
            });
        };

        addAndMakeVisible(slot.slider);

        slot.label.setText(slot.defaultText, juce::dontSendNotification);
        slot.label.setFont(juce::FontOptions(10.5f, juce::Font::bold));
        slot.label.setJustificationType(juce::Justification::centred);
        slot.label.setColour(juce::Label::textColourId, juce::Colour(0xFFC4D0E0));
        addAndMakeVisible(slot.label);

        attachments[static_cast<size_t>(index)] =
            std::make_unique<SliderAttachment>(apvts, paramId, slot.slider);
    }

    juce::AudioProcessorValueTreeState& apvts;
    MidiControlManager&                 midiController;

    juce::Label      titleLabel;
    juce::Label      subtitleLabel;
    juce::TextButton hideButton;

    std::array<MacroSlot, NumMacros>                         slots;
    std::array<std::unique_ptr<SliderAttachment>, NumMacros> attachments;
};

} // namespace Everyverb
