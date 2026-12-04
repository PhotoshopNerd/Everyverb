#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "../DSP/NodeFactory.h"

namespace Everyverb
{

enum class NodeVisualTheme
{
    SleekCyan,
    VocalViolet,
    SlamOrange,
    OrbitIndigo,
    StepEmerald,
    VintageAmber
};

inline NodeVisualTheme getThemeForNodeType(ReverbNodeType type) noexcept
{
    switch (type)
    {
        case ReverbNodeType::ChoirVerb:
        case ReverbNodeType::Chorale:
        case ReverbNodeType::Shimmer:
            return NodeVisualTheme::VocalViolet;

        case ReverbNodeType::OttVerb:
        case ReverbNodeType::Gated:
        case ReverbNodeType::FuzzVerb:
            return NodeVisualTheme::SlamOrange;

        case ReverbNodeType::OrbitVerb:
        case ReverbNodeType::Cloud:
        case ReverbNodeType::SpectralFreeze:
            return NodeVisualTheme::OrbitIndigo;

        case ReverbNodeType::StepVerb:
        case ReverbNodeType::Granular:
        case ReverbNodeType::Reverse:
            return NodeVisualTheme::StepEmerald;

        case ReverbNodeType::Spring:
        case ReverbNodeType::OilCan:
        case ReverbNodeType::TapeEchoVerb:
        case ReverbNodeType::Plate:
            return NodeVisualTheme::VintageAmber;

        default:
            return NodeVisualTheme::SleekCyan;
    }
}

inline juce::String getThemeBadgeText(NodeVisualTheme theme)
{
    switch (theme)
    {
        case NodeVisualTheme::VocalViolet:  return "CHOIR";
        case NodeVisualTheme::SlamOrange:   return "OTT";
        case NodeVisualTheme::OrbitIndigo:  return "ORBIT";
        case NodeVisualTheme::StepEmerald:  return "STEP";
        case NodeVisualTheme::VintageAmber: return "TAPE/MECH";
        default:                            return "SPACE";
    }
}

class NodeThemeLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void setTheme(NodeVisualTheme newTheme)
    {
        currentTheme = newTheme;
        switch (currentTheme)
        {
            case NodeVisualTheme::VocalViolet:
                accent = juce::Colour(0xFFB388FF);
                cardBg = juce::Colour(0xFF191528);
                break;
            case NodeVisualTheme::SlamOrange:
                accent = juce::Colour(0xFFFF8A3D);
                cardBg = juce::Colour(0xFF241812);
                break;
            case NodeVisualTheme::OrbitIndigo:
                accent = juce::Colour(0xFF6EA8FF);
                cardBg = juce::Colour(0xFF13192B);
                break;
            case NodeVisualTheme::StepEmerald:
                accent = juce::Colour(0xFF3EE59D);
                cardBg = juce::Colour(0xFF11221C);
                break;
            case NodeVisualTheme::VintageAmber:
                accent = juce::Colour(0xFFFFC14D);
                cardBg = juce::Colour(0xFF231D12);
                break;
            default:
                accent = juce::Colour(0xFF4ADEDE);
                cardBg = juce::Colour(0xFF131A24);
                break;
        }
    }

    juce::Colour getAccentColour() const noexcept { return accent; }
    juce::Colour getCardBgColour() const noexcept { return cardBg; }

    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPosProportional, float rotaryStartAngle,
                          float rotaryEndAngle, juce::Slider&) override
    {
        const auto bounds = juce::Rectangle<int>(x, y, width, height).toFloat().reduced(4.0f);
        const float radius = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto centre  = bounds.getCentre();
        const float angle  = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);

        g.setColour(juce::Colour(0xFF0E121A));
        g.fillEllipse(centre.x - radius, centre.y - radius, radius * 2.0f, radius * 2.0f);

        juce::Path track;
        track.addCentredArc(centre.x, centre.y, radius - 2.5f, radius - 2.5f,
                            0.0f, rotaryStartAngle, rotaryEndAngle, true);
        g.setColour(juce::Colour(0xFF2A3446));
        g.strokePath(track, juce::PathStrokeType(2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        juce::Path valueArc;
        valueArc.addCentredArc(centre.x, centre.y, radius - 2.5f, radius - 2.5f,
                               0.0f, rotaryStartAngle, angle, true);
        g.setColour(accent);
        g.strokePath(valueArc, juce::PathStrokeType(2.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        juce::Path pointer;
        pointer.addRoundedRectangle(-1.4f, -radius + 3.0f, 2.8f, radius * 0.55f, 1.4f);
        g.setColour(juce::Colours::white);
        g.fillPath(pointer, juce::AffineTransform::rotation(angle).translated(centre.x, centre.y));
    }

private:
    NodeVisualTheme currentTheme = NodeVisualTheme::SleekCyan;
    juce::Colour    accent       { 0xFF4ADEDE };
    juce::Colour    cardBg       { 0xFF131A24 };
};

} // namespace Everyverb
