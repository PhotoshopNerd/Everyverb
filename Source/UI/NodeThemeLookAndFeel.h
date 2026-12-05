#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "../DSP/NodeFactory.h"
#include <cmath>

namespace Everyverb
{

enum class NodeVisualTheme
{
    ChoirViolet,      // ChoirVerb, Chorale
    ShimmerAurora,    // Shimmer
    OttCrimson,       // OttVerb, FuzzVerb
    GatedConcrete,    // Gated
    OrbitCyan,        // OrbitVerb
    CloudMist,        // Cloud, SpectralFreeze
    StepEmerald,      // StepVerb, Granular
    ReverseTape,      // Reverse, TapeEchoVerb
    SpringTweed,      // Spring, OilCan
    PlateSteel,       // Plate
    RoomWalnut,       // Room
    ChamberCopper,    // Chamber
    HallRoyal,        // Hall
    CathedralGothic   // Cathedral
};

inline NodeVisualTheme getThemeForNodeType(ReverbNodeType type) noexcept
{
    switch (type)
    {
        case ReverbNodeType::ChoirVerb:
        case ReverbNodeType::Chorale:
            return NodeVisualTheme::ChoirViolet;

        case ReverbNodeType::Shimmer:
            return NodeVisualTheme::ShimmerAurora;

        case ReverbNodeType::OttVerb:
        case ReverbNodeType::FuzzVerb:
            return NodeVisualTheme::OttCrimson;

        case ReverbNodeType::Gated:
            return NodeVisualTheme::GatedConcrete;

        case ReverbNodeType::OrbitVerb:
            return NodeVisualTheme::OrbitCyan;

        case ReverbNodeType::Cloud:
        case ReverbNodeType::SpectralFreeze:
            return NodeVisualTheme::CloudMist;

        case ReverbNodeType::StepVerb:
        case ReverbNodeType::Granular:
            return NodeVisualTheme::StepEmerald;

        case ReverbNodeType::Reverse:
        case ReverbNodeType::TapeEchoVerb:
            return NodeVisualTheme::ReverseTape;

        case ReverbNodeType::Spring:
        case ReverbNodeType::OilCan:
            return NodeVisualTheme::SpringTweed;

        case ReverbNodeType::Plate:
            return NodeVisualTheme::PlateSteel;

        case ReverbNodeType::Room:
            return NodeVisualTheme::RoomWalnut;

        case ReverbNodeType::Chamber:
            return NodeVisualTheme::ChamberCopper;

        case ReverbNodeType::Cathedral:
            return NodeVisualTheme::CathedralGothic;

        case ReverbNodeType::Hall:
        default:
            return NodeVisualTheme::HallRoyal;
    }
}

inline juce::String getThemeBadgeText(NodeVisualTheme theme)
{
    switch (theme)
    {
        case NodeVisualTheme::ChoirViolet:     return "CHOIR";
        case NodeVisualTheme::ShimmerAurora:   return "SHIMMER";
        case NodeVisualTheme::OttCrimson:      return "OTT SLAM";
        case NodeVisualTheme::GatedConcrete:   return "GATED";
        case NodeVisualTheme::OrbitCyan:       return "ORBIT";
        case NodeVisualTheme::CloudMist:       return "CLOUD";
        case NodeVisualTheme::StepEmerald:     return "STEP SEQ";
        case NodeVisualTheme::ReverseTape:     return "TAPE/REV";
        case NodeVisualTheme::SpringTweed:     return "SPRING";
        case NodeVisualTheme::PlateSteel:      return "PLATE";
        case NodeVisualTheme::RoomWalnut:      return "ROOM";
        case NodeVisualTheme::ChamberCopper:   return "CHAMBER";
        case NodeVisualTheme::CathedralGothic: return "CATHEDRAL";
        case NodeVisualTheme::HallRoyal:
        default:                               return "HALL";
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
            case NodeVisualTheme::ChoirViolet:
                accent          = juce::Colour(0xFFC084FC);
                secondaryAccent = juce::Colour(0xFFF472B6);
                cardTop         = juce::Colour(0xFF211638);
                cardBottom      = juce::Colour(0xFF110B1E);
                knobCapTop      = juce::Colour(0xFF342654);
                knobCapBottom   = juce::Colour(0xFF171026);
                break;

            case NodeVisualTheme::ShimmerAurora:
                accent          = juce::Colour(0xFF38BDF8);
                secondaryAccent = juce::Colour(0xFFA78BFA);
                cardTop         = juce::Colour(0xFF121E2E);
                cardBottom      = juce::Colour(0xFF0A101A);
                knobCapTop      = juce::Colour(0xFF243852);
                knobCapBottom   = juce::Colour(0xFF101926);
                break;

            case NodeVisualTheme::OttCrimson:
                accent          = juce::Colour(0xFFFF4D6D);
                secondaryAccent = juce::Colour(0xFFFFB703);
                cardTop         = juce::Colour(0xFF2C1318);
                cardBottom      = juce::Colour(0xFF14080B);
                knobCapTop      = juce::Colour(0xFF262629);
                knobCapBottom   = juce::Colour(0xFF101012);
                break;

            case NodeVisualTheme::GatedConcrete:
                accent          = juce::Colour(0xFFF3F4F6);
                secondaryAccent = juce::Colour(0xFF9CA3AF);
                cardTop         = juce::Colour(0xFF29292B);
                cardBottom      = juce::Colour(0xFF141416);
                knobCapTop      = juce::Colour(0xFF3F3F46);
                knobCapBottom   = juce::Colour(0xFF18181B);
                break;

            case NodeVisualTheme::OrbitCyan:
                accent          = juce::Colour(0xFF22D3EE);
                secondaryAccent = juce::Colour(0xFF38BDF8);
                cardTop         = juce::Colour(0xFF0E2930);
                cardBottom      = juce::Colour(0xFF071418);
                knobCapTop      = juce::Colour(0xFF1D434F);
                knobCapBottom   = juce::Colour(0xFF0C1E24);
                break;

            case NodeVisualTheme::CloudMist:
                accent          = juce::Colour(0xFF67E8F9);
                secondaryAccent = juce::Colour(0xFF818CF8);
                cardTop         = juce::Colour(0xFF182236);
                cardBottom      = juce::Colour(0xFF0D1320);
                knobCapTop      = juce::Colour(0xFF2B3A57);
                knobCapBottom   = juce::Colour(0xFF131A29);
                break;

            case NodeVisualTheme::StepEmerald:
                accent          = juce::Colour(0xFF34D399);
                secondaryAccent = juce::Colour(0xFFA3E635);
                cardTop         = juce::Colour(0xFF102A20);
                cardBottom      = juce::Colour(0xFF081510);
                knobCapTop      = juce::Colour(0xFF1F3D31);
                knobCapBottom   = juce::Colour(0xFF0D1C16);
                break;

            case NodeVisualTheme::ReverseTape:
                accent          = juce::Colour(0xFFE879F9);
                secondaryAccent = juce::Colour(0xFFFBBF24);
                cardTop         = juce::Colour(0xFF24162B);
                cardBottom      = juce::Colour(0xFF120B17);
                knobCapTop      = juce::Colour(0xFF3B2845);
                knobCapBottom   = juce::Colour(0xFF1A1120);
                break;

            case NodeVisualTheme::SpringTweed:
                accent          = juce::Colour(0xFFF59E0B);
                secondaryAccent = juce::Colour(0xFFFCD34D);
                cardTop         = juce::Colour(0xFF291D13);
                cardBottom      = juce::Colour(0xFF160F0A);
                knobCapTop      = juce::Colour(0xFF4A351E);
                knobCapBottom   = juce::Colour(0xFF1F160C);
                break;

            case NodeVisualTheme::PlateSteel:
                accent          = juce::Colour(0xFFE2E8F0);
                secondaryAccent = juce::Colour(0xFF94A3B8);
                cardTop         = juce::Colour(0xFF2E343D);
                cardBottom      = juce::Colour(0xFF171B21);
                knobCapTop      = juce::Colour(0xFF64748B);
                knobCapBottom   = juce::Colour(0xFF1E293B);
                break;

            case NodeVisualTheme::RoomWalnut:
                accent          = juce::Colour(0xFFFBBF24);
                secondaryAccent = juce::Colour(0xFFD97706);
                cardTop         = juce::Colour(0xFF2B1F16);
                cardBottom      = juce::Colour(0xFF160F0B);
                knobCapTop      = juce::Colour(0xFF523824);
                knobCapBottom   = juce::Colour(0xFF21160D);
                break;

            case NodeVisualTheme::ChamberCopper:
                accent          = juce::Colour(0xFFFB923C);
                secondaryAccent = juce::Colour(0xFFFDBA74);
                cardTop         = juce::Colour(0xFF2B1B15);
                cardBottom      = juce::Colour(0xFF160D0A);
                knobCapTop      = juce::Colour(0xFF573324);
                knobCapBottom   = juce::Colour(0xFF21130D);
                break;

            case NodeVisualTheme::CathedralGothic:
                accent          = juce::Colour(0xFF818CF8);
                secondaryAccent = juce::Colour(0xFFE879F9);
                cardTop         = juce::Colour(0xFF211C38);
                cardBottom      = juce::Colour(0xFF100E1D);
                knobCapTop      = juce::Colour(0xFF4B382A);
                knobCapBottom   = juce::Colour(0xFF1D1612);
                break;

            case NodeVisualTheme::HallRoyal:
            default:
                accent          = juce::Colour(0xFF60A5FA);
                secondaryAccent = juce::Colour(0xFFFBBF24);
                cardTop         = juce::Colour(0xFF162238);
                cardBottom      = juce::Colour(0xFF0B111E);
                knobCapTop      = juce::Colour(0xFF263859);
                knobCapBottom   = juce::Colour(0xFF101829);
                break;
        }
    }

    juce::Colour getAccentColour() const noexcept          { return accent; }
    juce::Colour getSecondaryAccentColour() const noexcept { return secondaryAccent; }
    juce::Colour getCardBgColour() const noexcept          { return cardTop; }
    juce::Colour getCardBottomColour() const noexcept      { return cardBottom; }

    void drawCardSurface(juce::Graphics& g,
                         juce::Rectangle<float> bounds,
                         bool isSelected,
                         float rmsPulse,
                         float cornerRadius = 9.0f) const
    {
            juce::Graphics::ScopedSaveState state(g);

            juce::Path clipPath;
            clipPath.addRoundedRectangle(bounds, cornerRadius);
            g.reduceClipRegion(clipPath);

            // 1. Directional Gradient Base
            juce::ColourGradient grad(cardTop, bounds.getTopLeft(),
                                      cardBottom, bounds.getBottomRight(), false);
            g.setGradientFill(grad);
            g.fillRect(bounds);

            // 2. Engine-Specific Procedural Material Texture
            drawProceduralTexture(g, bounds);

            // 3. Subtle Top Header Band & Specular Edge Highlight
            auto headerStrip = bounds.withHeight(24.0f);
            g.setColour(juce::Colours::black.withAlpha(0.28f));
            g.fillRect(headerStrip);
            g.setColour(accent.withAlpha(0.22f));
            g.drawHorizontalLine(juce::roundToInt(headerStrip.getBottom()), bounds.getX(), bounds.getRight());

            g.setColour(juce::Colours::white.withAlpha(currentTheme == NodeVisualTheme::PlateSteel ? 0.24f : 0.09f));
            g.drawHorizontalLine(juce::roundToInt(bounds.getY() + 1.0f), bounds.getX() + 4.0f, bounds.getRight() - 4.0f);
        }
        // 4. Outer Border & Active Audio Pulse Glow
        if (isSelected || rmsPulse > 0.08f)
        {
            const float glowAlpha = isSelected ? 0.32f : (rmsPulse * 0.24f);
            g.setColour(accent.withAlpha(glowAlpha));
            g.drawRoundedRectangle(bounds.expanded(1.5f), cornerRadius + 1.5f, 3.0f);
        }

        g.setColour(isSelected ? juce::Colours::white : accent.withAlpha(0.72f + rmsPulse * 0.28f));
        g.drawRoundedRectangle(bounds, cornerRadius, isSelected ? 2.0f : 1.35f);
    }

    void drawRotaryKnobVisual(juce::Graphics& g,
                              juce::Rectangle<float> dialBounds,
                              float sliderPosProportional,
                              float rotaryStartAngle,
                              float rotaryEndAngle,
                              bool isHighlighted = false) const
    {
        const auto bounds  = dialBounds.reduced(2.0f);
        const float radius = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.5f;
        if (radius <= 3.0f)
            return;

        const auto centre = bounds.getCentre();
        const float angle = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);
        const float trackRadius = radius - 2.2f;
        const float capRadius   = juce::jmax(3.0f, radius - 5.2f);

        // Background track arc
        juce::Path track;
        track.addCentredArc(centre.x, centre.y, trackRadius, trackRadius,
                            0.0f, rotaryStartAngle, rotaryEndAngle, true);
        g.setColour(juce::Colour(0xFF0A0D13).withAlpha(0.85f));
        g.strokePath(track, juce::PathStrokeType(2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Active gradient value arc
        if (sliderPosProportional > 0.002f)
        {
            juce::Path valueArc;
            valueArc.addCentredArc(centre.x, centre.y, trackRadius, trackRadius,
                                   0.0f, rotaryStartAngle, angle, true);

            juce::ColourGradient arcGrad(accent, bounds.getBottomLeft(),
                                         secondaryAccent, bounds.getTopRight(), false);
            g.setGradientFill(arcGrad);
            g.strokePath(valueArc, juce::PathStrokeType(isHighlighted ? 3.1f : 2.6f,
                                                        juce::PathStrokeType::curved,
                                                        juce::PathStrokeType::rounded));
        }

        // Drop shadow under physical knob cap
        g.setColour(juce::Colours::black.withAlpha(0.55f));
        g.fillEllipse(centre.x - capRadius, centre.y - capRadius + 1.5f, capRadius * 2.0f, capRadius * 2.0f);

        // Textured metallic / resin knob cap
        juce::ColourGradient capGrad(knobCapTop, centre.x, centre.y - capRadius,
                                     knobCapBottom, centre.x, centre.y + capRadius, false);
        g.setGradientFill(capGrad);
        g.fillEllipse(centre.x - capRadius, centre.y - capRadius, capRadius * 2.0f, capRadius * 2.0f);

        // Rim highlight tailored to material
        const bool metallicRim = (currentTheme == NodeVisualTheme::PlateSteel
                               || currentTheme == NodeVisualTheme::RoomWalnut
                               || currentTheme == NodeVisualTheme::CathedralGothic
                               || currentTheme == NodeVisualTheme::HallRoyal);
        g.setColour(metallicRim ? secondaryAccent.withAlpha(0.65f) : juce::Colours::white.withAlpha(0.18f));
        g.drawEllipse(centre.x - capRadius, centre.y - capRadius, capRadius * 2.0f, capRadius * 2.0f, 1.0f);

        // Indicator pointer
        juce::Path pointer;
        const float ptrW = juce::jmax(1.8f, capRadius * 0.18f);
        const float ptrH = juce::jmax(3.5f, capRadius * 0.56f);
        pointer.addRoundedRectangle(-ptrW * 0.5f, -capRadius + 1.6f, ptrW, ptrH, ptrW * 0.5f);
        g.setColour(isHighlighted ? secondaryAccent : juce::Colours::white);
        g.fillPath(pointer, juce::AffineTransform::rotation(angle).translated(centre.x, centre.y));
    }

    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPosProportional, float rotaryStartAngle,
                          float rotaryEndAngle, juce::Slider& slider) override
    {
        drawRotaryKnobVisual(g,
                             juce::Rectangle<int>(x, y, width, height).toFloat().reduced(2.0f),
                             sliderPosProportional,
                             rotaryStartAngle,
                             rotaryEndAngle,
                             slider.isMouseOverOrDragging());
    }

private:
    void drawProceduralTexture(juce::Graphics& g, juce::Rectangle<float> b) const
    {
        switch (currentTheme)
        {
            case NodeVisualTheme::ChoirViolet:
            case NodeVisualTheme::ShimmerAurora:
            {
                // Flowing harmonic sine wave ribbons
                g.setColour(accent.withAlpha(0.09f));
                for (int w = 0; w < 2; ++w)
                {
                    juce::Path wave;
                    const float yMid = b.getY() + b.getHeight() * (0.48f + 0.16f * static_cast<float>(w));
                    const float amp  = 7.0f + 3.0f * static_cast<float>(w);
                    for (float x = b.getX(); x <= b.getRight(); x += 4.0f)
                    {
                        const float phase = (x - b.getX()) * 0.045f + static_cast<float>(w) * 1.4f;
                        const float y = yMid + std::sin(phase) * amp;
                        if (x == b.getX()) wave.startNewSubPath(x, y);
                        else wave.lineTo(x, y);
                    }
                    g.strokePath(wave, juce::PathStrokeType(1.3f));
                }
                break;
            }

            case NodeVisualTheme::OttCrimson:
            {
                // Carbon-fiber diagonal weave + top vent perforations
                g.setColour(juce::Colours::white.withAlpha(0.035f));
                for (float d = -b.getHeight(); d < b.getWidth() + b.getHeight(); d += 6.0f)
                    g.drawLine(b.getX() + d, b.getY(), b.getX() + d - b.getHeight(), b.getBottom(), 1.0f);

                g.setColour(juce::Colours::black.withAlpha(0.45f));
                for (float x = b.getX() + 10.0f; x < b.getRight() - 10.0f; x += 6.0f)
                    g.fillEllipse(x, b.getBottom() - 7.0f, 2.5f, 2.5f);
                break;
            }

            case NodeVisualTheme::OrbitCyan:
            case NodeVisualTheme::CloudMist:
            {
                // Concentric orbital radar rings
                const auto c = b.getCentre();
                g.setColour(accent.withAlpha(0.08f));
                for (float r = 18.0f; r < b.getWidth() * 0.55f; r += 16.0f)
                    g.drawEllipse(c.x - r, c.y - r, r * 2.0f, r * 2.0f, 1.0f);
                break;
            }

            case NodeVisualTheme::StepEmerald:
            {
                // Crisp cyber matrix micro-grid
                g.setColour(accent.withAlpha(0.06f));
                for (float x = b.getX() + 12.0f; x < b.getRight(); x += 12.0f)
                    g.drawVerticalLine(juce::roundToInt(x), b.getY() + 24.0f, b.getBottom());
                for (float y = b.getY() + 36.0f; y < b.getBottom(); y += 12.0f)
                    g.drawHorizontalLine(juce::roundToInt(y), b.getX(), b.getRight());
                break;
            }

            case NodeVisualTheme::PlateSteel:
            case NodeVisualTheme::GatedConcrete:
            {
                // Brushed horizontal metal / raw concrete grain lines
                g.setColour(juce::Colours::white.withAlpha(0.045f));
                for (float y = b.getY() + 26.0f; y < b.getBottom(); y += 3.0f)
                    g.drawHorizontalLine(juce::roundToInt(y), b.getX() + 2.0f, b.getRight() - 2.0f);
                break;
            }

            case NodeVisualTheme::RoomWalnut:
            case NodeVisualTheme::ChamberCopper:
            case NodeVisualTheme::SpringTweed:
            {
                // Warm acoustic wood / tweed crosshatch grain
                g.setColour(secondaryAccent.withAlpha(0.045f));
                for (float y = b.getY() + 26.0f; y < b.getBottom(); y += 5.0f)
                    g.drawHorizontalLine(juce::roundToInt(y), b.getX(), b.getRight());
                break;
            }

            case NodeVisualTheme::CathedralGothic:
            case NodeVisualTheme::HallRoyal:
            default:
            {
                // Architectural gothic / concert hall vertical colonnade lines
                g.setColour(accent.withAlpha(0.055f));
                for (float x = b.getX() + 22.0f; x < b.getRight() - 12.0f; x += 26.0f)
                    g.drawVerticalLine(juce::roundToInt(x), b.getY() + 25.0f, b.getBottom() - 4.0f);
                break;
            }
        }
    }

    NodeVisualTheme currentTheme    = NodeVisualTheme::HallRoyal;
    juce::Colour    accent          { 0xFF60A5FA };
    juce::Colour    secondaryAccent { 0xFFFBBF24 };
    juce::Colour    cardTop         { 0xFF162238 };
    juce::Colour    cardBottom      { 0xFF0B111E };
    juce::Colour    knobCapTop      { 0xFF263859 };
    juce::Colour    knobCapBottom   { 0xFF101829 };
};

} // namespace Everyverb
