#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

namespace Everyverb
{

class MidiLearnBannerComponent : public juce::Component
{
public:
    std::function<void()> onCancelRequested;

    MidiLearnBannerComponent()
    {
        statusLabel.setFont(juce::FontOptions(12.0f, juce::Font::bold));
        statusLabel.setColour(juce::Label::textColourId, juce::Colour(0xFFFFE6A3));
        statusLabel.setJustificationType(juce::Justification::centredLeft);
        addAndMakeVisible(statusLabel);

        cancelButton.setButtonText("Cancel (Esc)");
        cancelButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF3A2812));
        cancelButton.setColour(juce::TextButton::textColourOffId, juce::Colour(0xFFFFD166));
        cancelButton.onClick = [this]
        {
            if (onCancelRequested)
                onCancelRequested();
        };
        addAndMakeVisible(cancelButton);
    }

    void showTarget(const juce::String& targetDescription)
    {
        statusLabel.setText("MIDI LEARN ACTIVE  —  Move any hardware knob or fader to bind:  "
                                + targetDescription,
                            juce::dontSendNotification);
        setVisible(true);
    }

    void paint(juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        g.setColour(juce::Colour(0xFF2B1E0E));
        g.fillRect(b);

        g.setColour(juce::Colour(0xFFFFB703));
        g.fillRect(b.removeFromLeft(4.0f));
        g.drawHorizontalLine(getHeight() - 1, 0.0f, static_cast<float>(getWidth()));
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(12, 4);
        cancelButton.setBounds(area.removeFromRight(96));
        area.removeFromRight(8);
        statusLabel.setBounds(area);
    }

private:
    juce::Label      statusLabel;
    juce::TextButton cancelButton;
};

} // namespace Everyverb
