#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

enum class NodeVisualTheme
{
    Obsidian,
    PlateSteel,
    WarmAnalog,
    DeepSpace
};

class NodeThemeLookAndFeel : public juce::LookAndFeel_V4
{
public:
    NodeThemeLookAndFeel()
    {
        setColour(juce::Slider::textBoxTextColourId, juce::Colour(0xFFE2E8F0));
        setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0xFF0F131A));
        setColour(juce::Label::textColourId, juce::Colour(0xFF94A3B8));
    }

    void setTheme(NodeVisualTheme theme) { currentTheme = theme; }

    //==========================================================================
    // 1. HARDWARE ROTARY KNOB (Works for both Node Knobs & Large Bottom Knobs)
    //==========================================================================
    void drawRotarySlider(juce::Graphics& g,
                          int x, int y, int width, int height,
                          float sliderPosProportional,
                          float rotaryStartAngle,
                          float rotaryEndAngle,
                          juce::Slider& slider) override
    {
        auto bounds = juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                                             static_cast<float>(width), static_cast<float>(height)).reduced(4.0f);
        const float diameter = juce::jmin(bounds.getWidth(), bounds.getHeight());
        const float radius   = diameter * 0.5f;
        const auto centre    = bounds.getCentre();
        const float angle    = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);

        // Accent colour (falls back to electric cyan if not set on the slider)
        auto accent = slider.findColour(juce::Slider::rotarySliderFillColourId);
        if (accent.isTransparent() || accent == juce::Colour(0xff42a2c8))
            accent = juce::Colour(0xFF38BDF8); // Cyan LED glow

        // A. Background Track Arc (Recessed dark groove)
        const float arcRadius = radius - 3.0f;
        const float arcThickness = juce::jlimit(2.0f, 4.5f, diameter * 0.055f);

        juce::Path backgroundArc;
        backgroundArc.addCentredArc(centre.x, centre.y, arcRadius, arcRadius, 0.0f,
                                    rotaryStartAngle, rotaryEndAngle, true);
        g.setColour(juce::Colour(0xFF0B0E14));
        g.strokePath(backgroundArc, juce::PathStrokeType(arcThickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // B. Active Glowing LED Value Arc
        if (sliderPosProportional > 0.001f)
        {
            juce::Path valueArc;
            valueArc.addCentredArc(centre.x, centre.y, arcRadius, arcRadius, 0.0f,
                                   rotaryStartAngle, angle, true);

            // Outer bloom pass
            g.setColour(accent.withAlpha(0.22f));
            g.strokePath(valueArc, juce::PathStrokeType(arcThickness * 2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

            // Core LED pass
            g.setColour(accent);
            g.strokePath(valueArc, juce::PathStrokeType(arcThickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // C. Knob Drop Shadow
        const float knobRadius = radius * 0.74f;
        auto knobBounds = juce::Rectangle<float>(knobRadius * 2.0f, knobRadius * 2.0f).withCentre(centre);

        g.setColour(juce::Colours::black.withAlpha(0.55f));
        g.fillEllipse(knobBounds.translated(0.0f, diameter * 0.04f).expanded(1.5f));

        // D. Outer Machined Metallic Bezel
        juce::ColourGradient bezelGrad(juce::Colour(0xFF475569), knobBounds.getTopLeft(),
                                       juce::Colour(0xFF0F172A), knobBounds.getBottomRight(), false);
        g.setGradientFill(bezelGrad);
        g.fillEllipse(knobBounds);

        // E. Inner Brushed Dark Cap
        auto capBounds = knobBounds.reduced(juce::jmax(1.5f, diameter * 0.045f));
        juce::ColourGradient capGrad(juce::Colour(0xFF2A313D), capBounds.getCentreX(), capBounds.getY(),
                                     juce::Colour(0xFF141820), capBounds.getCentreX(), capBounds.getBottom(), false);
        g.setGradientFill(capGrad);
        g.fillEllipse(capBounds);

        // Subtle top specular rim on the cap
        g.setColour(juce::Colours::white.withAlpha(0.14f));
        g.drawEllipse(capBounds.reduced(0.5f), 1.0f);

        // F. Glowing Pointer Indicator Line
        juce::Path pointer;
        const float pointerLength    = knobRadius * 0.52f;
        const float pointerThickness = juce::jlimit(1.8f, 3.2f, diameter * 0.045f);
        pointer.addRoundedRectangle(-pointerThickness * 0.5f, -knobRadius + 3.0f,
                                    pointerThickness, pointerLength, pointerThickness * 0.5f);
        pointer.applyTransform(juce::AffineTransform::rotation(angle).translated(centre.x, centre.y));

        g.setColour(accent.withAlpha(0.35f));
        g.strokePath(pointer, juce::PathStrokeType(2.5f));
        g.setColour(juce::Colours::white.withAlpha(0.92f));
        g.fillPath(pointer);
    }

    //==========================================================================
    // 2. NODE CARD SURFACE (Safe ScopedSaveState — No .restore() call)
    //==========================================================================
    void drawCardSurface(juce::Graphics& g,
                         juce::Rectangle<float> bounds,
                         juce::Colour accent,
                         bool isSelected,
                         float cornerRadius = 10.0f)
    {
        // Soft elevation shadow behind the node
        g.setColour(juce::Colours::black.withAlpha(0.45f));
        g.fillRoundedRectangle(bounds.translated(0.0f, 4.0f).expanded(1.0f), cornerRadius + 1.0f);

        const juce::Colour cardTop    = (currentTheme == NodeVisualTheme::PlateSteel) ? juce::Colour(0xFF2C3440) : juce::Colour(0xFF1E242E);
        const juce::Colour cardBottom = (currentTheme == NodeVisualTheme::PlateSteel) ? juce::Colour(0xFF1A2029) : juce::Colour(0xFF12161D);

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

            // 2. Subtle Top Header Band & Accent Divider
            auto headerStrip = bounds.withHeight(26.0f);
            g.setColour(juce::Colours::black.withAlpha(0.32f));
            g.fillRect(headerStrip);

            g.setColour(accent.withAlpha(0.35f));
            g.drawHorizontalLine(juce::roundToInt(headerStrip.getBottom()), bounds.getX(), bounds.getRight());

            // 3. Top Specular Edge Highlight
            g.setColour(juce::Colours::white.withAlpha(0.12f));
            g.drawHorizontalLine(juce::roundToInt(bounds.getY() + 1.0f), bounds.getX() + 6.0f, bounds.getRight() - 6.0f);
        }

        // 4. Outer Border & Active Selection Glow
        if (isSelected)
        {
            g.setColour(accent.withAlpha(0.28f));
            g.drawRoundedRectangle(bounds.expanded(1.5f), cornerRadius + 1.5f, 3.0f);
        }

        g.setColour(isSelected ? accent.withAlpha(0.85f) : juce::Colour(0xFF334155).withAlpha(0.75f));
        g.drawRoundedRectangle(bounds, cornerRadius, isSelected ? 1.6f : 1.0f);
    }

    //==========================================================================
    // 3. BOTTOM GLOBAL CONTROL BAR (Hardware Rack Panel)
    //==========================================================================
    void drawBottomBarBackground(juce::Graphics& g, juce::Rectangle<float> bounds)
    {
        juce::ColourGradient rackGrad(juce::Colour(0xFF1B2028), bounds.getX(), bounds.getY(),
                                      juce::Colour(0xFF0E1117), bounds.getX(), bounds.getBottom(), false);
        g.setGradientFill(rackGrad);
        g.fillRect(bounds);

        // Top metallic bevel highlight
        g.setColour(juce::Colours::white.withAlpha(0.10f));
        g.drawHorizontalLine(juce::roundToInt(bounds.getY()), bounds.getX(), bounds.getRight());

        // Recessed shadow line just beneath the bevel
        g.setColour(juce::Colours::black.withAlpha(0.55f));
        g.drawHorizontalLine(juce::roundToInt(bounds.getY() + 1.0f), bounds.getX(), bounds.getRight());
    }

    //==========================================================================
    // 4. GLOWING PATCH CABLE
    //==========================================================================
    void drawPatchCable(juce::Graphics& g,
                        juce::Point<float> start,
                        juce::Point<float> end,
                        juce::Colour cableColour)
    {
        const float dx = std::abs(end.x - start.x) * 0.5f;
        juce::Path cable;
        cable.startNewSubPath(start);
        cable.cubicTo(start.x + dx, start.y, end.x - dx, end.y, end.x, end.y);

        // Outer neon bloom
        g.setColour(cableColour.withAlpha(0.18f));
        g.strokePath(cable, juce::PathStrokeType(8.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Mid glow
        g.setColour(cableColour.withAlpha(0.45f));
        g.strokePath(cable, juce::PathStrokeType(4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Bright core wire
        g.setColour(cableColour.interpolatedWith(juce::Colours::white, 0.35f));
        g.strokePath(cable, juce::PathStrokeType(1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Metallic jack sockets at both ends
        for (auto pt : { start, end })
        {
            g.setColour(juce::Colour(0xFF0B0E14));
            g.fillEllipse(pt.x - 5.5f, pt.y - 5.5f, 11.0f, 11.0f);
            g.setColour(cableColour);
            g.fillEllipse(pt.x - 3.0f, pt.y - 3.0f, 6.0f, 6.0f);
        }
    }

private:
    NodeVisualTheme currentTheme = NodeVisualTheme::Obsidian;
};