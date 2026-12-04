#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "../DSP/StepVerbNode.h"
#include <array>
#include <cmath>
#include <functional>

namespace Everyverb
{

class StepSequencerGridComponent : public juce::Component,
                                   private juce::Timer
{
public:
    std::function<void(int stepIndex, float gateLevel)> onGateChanged;
    std::function<void(int stepIndex, float semitones)> onPitchChanged;

    StepSequencerGridComponent()
    {
        gates.fill(0.8f);
        semitones.fill(0.0f);
        startTimerHz(30);
    }

    ~StepSequencerGridComponent() override
    {
        stopTimer();
    }

    void setPattern(const std::array<float, StepVerbNode::NumSteps>& newGates,
                    const std::array<float, StepVerbNode::NumSteps>& newSemitones)
    {
        gates     = newGates;
        semitones = newSemitones;
        repaint();
    }

    void setPlayheadStep(int step) noexcept
    {
        if (playheadStep != step)
        {
            playheadStep = step;
            repaint();
        }
    }

    void paint(juce::Graphics& g) override
    {
        auto bounds = getLocalBounds().toFloat();
        g.setColour(juce::Colour(0xFF0E1514));
        g.fillRoundedRectangle(bounds, 6.0f);

        g.setColour(juce::Colour(0xFF233834));
        g.drawRoundedRectangle(bounds, 6.0f, 1.0f);

        const float midY = bounds.getCentreY();
        g.setColour(juce::Colour(0xFF233834));
        g.drawHorizontalLine(static_cast<int>(midY), bounds.getX() + 4.0f, bounds.getRight() - 4.0f);

        const float cellW = (bounds.getWidth() - 8.0f) / static_cast<float>(StepVerbNode::NumSteps);

        for (int i = 0; i < StepVerbNode::NumSteps; ++i)
        {
            const float x = bounds.getX() + 4.0f + static_cast<float>(i) * cellW;
            auto cell = juce::Rectangle<float>(x, bounds.getY() + 3.0f, cellW - 2.0f, bounds.getHeight() - 6.0f);

            if (i == playheadStep)
            {
                g.setColour(juce::Colour(0xFF3EE59D).withAlpha(0.18f));
                g.fillRoundedRectangle(cell, 3.0f);
            }

            // Top half: Gate bar (0..1)
            auto topHalf = cell.withBottom(midY - 2.0f);
            const float gateH = topHalf.getHeight() * std::clamp(gates[static_cast<size_t>(i)], 0.0f, 1.0f);
            g.setColour(juce::Colour(0xFF3EE59D));
            g.fillRoundedRectangle(topHalf.withTop(topHalf.getBottom() - gateH), 2.0f);

            // Bottom half: Pitch bar (-24..+24 semitones)
            auto botHalf = cell.withTop(midY + 2.0f);
            const float semiNorm = std::clamp(semitones[static_cast<size_t>(i)] / 24.0f, -1.0f, 1.0f);
            const float pitchMid = botHalf.getCentreY();
            const float barH     = std::abs(semiNorm) * (botHalf.getHeight() * 0.45f);
            g.setColour(semiNorm >= 0.0f ? juce::Colour(0xFF7BE8FF) : juce::Colour(0xFFFFA857));
            if (semiNorm >= 0.0f)
                g.fillRect(botHalf.getX(), pitchMid - barH, botHalf.getWidth(), std::max(2.0f, barH));
            else
                g.fillRect(botHalf.getX(), pitchMid, botHalf.getWidth(), std::max(2.0f, barH));
        }
    }

    void mouseDown(const juce::MouseEvent& e) override { handleDrag(e); }
    void mouseDrag(const juce::MouseEvent& e) override { handleDrag(e); }

private:
    void timerCallback() override
    {
        if (isVisible())
            repaint();
    }

    void handleDrag(const juce::MouseEvent& e)
    {
        const auto b = getLocalBounds().toFloat().reduced(4.0f, 3.0f);
        if (b.getWidth() <= 1.0f || b.getHeight() <= 1.0f)
            return;

        const float cellW = b.getWidth() / static_cast<float>(StepVerbNode::NumSteps);
        const int idx = std::clamp(static_cast<int>((e.position.x - b.getX()) / cellW),
                                   0, StepVerbNode::NumSteps - 1);

        const float midY = b.getCentreY();
        if (e.position.y <= midY)
        {
            const float normGate = std::clamp((midY - e.position.y) / (b.getHeight() * 0.5f), 0.0f, 1.0f);
            gates[static_cast<size_t>(idx)] = normGate;
            if (onGateChanged)
                onGateChanged(idx, normGate);
        }
        else
        {
            const float botTop = midY + 2.0f;
            const float botH   = std::max(4.0f, b.getBottom() - botTop);
            const float rel    = std::clamp((e.position.y - botTop) / botH, 0.0f, 1.0f);
            const float rawSt  = (0.5f - rel) * 48.0f;
            const float snapped = std::round(rawSt);
            semitones[static_cast<size_t>(idx)] = snapped;
            if (onPitchChanged)
                onPitchChanged(idx, snapped);
        }
        repaint();
    }

    std::array<float, StepVerbNode::NumSteps> gates {};
    std::array<float, StepVerbNode::NumSteps> semitones {};
    int playheadStep = 0;
};

} // namespace Everyverb
