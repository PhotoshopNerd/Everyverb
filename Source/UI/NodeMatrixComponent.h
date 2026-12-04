#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "../DSP/DynamicReverbGraph.h"
#include "../State/EveryverbState.h"
#include "NodeThemeLookAndFeel.h"
#include <cmath>
#include <functional>
#include <vector>

namespace Everyverb
{

class NodeMatrixComponent : public juce::Component,
                            private juce::Timer
{
public:
    std::function<void(int nodeId, ReverbNodeType type, const juce::String& name)> onNodeSelected;
    std::function<void(int nodeId)>                                                onNodeDeleteRequested;
    std::function<void(int nodeId, float newX, float newY)>                        onNodeMoved;
    std::function<bool(int fromId, int toId)>                                      onCableConnectRequested;
    std::function<void(int fromId, int toId)>                                      onCableDisconnectRequested;
    std::function<void()>                                                          onEscapePressed;

    NodeMatrixComponent()
    {
        setWantsKeyboardFocus(true);
        startTimerHz(30);
    }

    ~NodeMatrixComponent() override
    {
        stopTimer();
    }

    void loadFromSnapshot(const GraphSnapshot& snap)
    {
        snapshot       = snap;
        pendingFromId  = -999;
        repaint();
    }

    void setLevelProvider(std::function<float(int)> provider)
    {
        levelProvider = std::move(provider);
    }

    void setSelectedNodeId(int nodeId)
    {
        selectedNodeId = nodeId;
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();
        g.fillAll(juce::Colour(0xFF0B0E14));

        // Subtle grid dots
        g.setColour(juce::Colour(0xFF1A2230));
        for (float x = 24.0f; x < bounds.getWidth(); x += 28.0f)
            for (float y = 24.0f; y < bounds.getHeight(); y += 28.0f)
                g.fillEllipse(x - 1.0f, y - 1.0f, 2.0f, 2.0f);

        // Draw cables with animated signal flow particles
        for (const auto& c : snapshot.cables)
        {
            const auto p1 = getOutputPortPos(c.fromNodeId);
            const auto p2 = getInputPortPos(c.toNodeId);
            drawPatchCable(g, p1, p2, levelProvider ? levelProvider(c.fromNodeId) : 0.0f);
        }

        // Draw pending cable wire if user clicked an output jack
        if (pendingFromId != -999)
        {
            const auto p1 = getOutputPortPos(pendingFromId);
            drawPatchCable(g, p1, lastMousePos, 0.5f);
        }

        // Fixed Input & Output I/O Jacks
        drawIoJack(g, getInputJackBounds(), "INPUT", false, true, levelProvider ? levelProvider(0) : 0.0f);
        drawIoJack(g, getOutputJackBounds(), "OUTPUT", true, false, levelProvider ? levelProvider(-1) : 0.0f);

        // Modular Reverb Blocks
        for (const auto& node : snapshot.nodes)
            drawReverbBlock(g, node);
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        grabKeyboardFocus();
        lastMousePos = e.position;

        // Right-click on a cable disconnects it; right-click on a node deletes it
        if (e.mods.isPopupMenu())
        {
            for (const auto& c : snapshot.cables)
            {
                const auto mid = (getOutputPortPos(c.fromNodeId) + getInputPortPos(c.toNodeId)) * 0.5f;
                if (mid.getDistanceFrom(e.position) < 22.0f)
                {
                    if (onCableDisconnectRequested)
                        onCableDisconnectRequested(c.fromNodeId, c.toNodeId);
                    return;
                }
            }

            for (int i = static_cast<int>(snapshot.nodes.size()) - 1; i >= 0; --i)
            {
                const auto& n = snapshot.nodes[static_cast<size_t>(i)];
                if (getNodeBounds(n).contains(e.position))
                {
                    if (onNodeDeleteRequested)
                        onNodeDeleteRequested(n.id);
                    return;
                }
            }
            return;
        }

        // Check output ports to start patching
        if (getOutputPortPos(0).getDistanceFrom(e.position) < 13.0f)
        {
            pendingFromId = 0;
            repaint();
            return;
        }
        for (const auto& n : snapshot.nodes)
        {
            if (getOutputPortPos(n.id).getDistanceFrom(e.position) < 13.0f)
            {
                pendingFromId = n.id;
                repaint();
                return;
            }
        }

        // Check input ports to complete patching
        if (pendingFromId != -999)
        {
            if (getInputPortPos(-1).getDistanceFrom(e.position) < 14.0f)
            {
                if (onCableConnectRequested)
                    onCableConnectRequested(pendingFromId, -1);
                pendingFromId = -999;
                repaint();
                return;
            }
            for (const auto& n : snapshot.nodes)
            {
                if (getInputPortPos(n.id).getDistanceFrom(e.position) < 14.0f)
                {
                    if (onCableConnectRequested)
                        onCableConnectRequested(pendingFromId, n.id);
                    pendingFromId = -999;
                    repaint();
                    return;
                }
            }
            pendingFromId = -999;
        }

        // Check node selection & drag start
        for (int i = static_cast<int>(snapshot.nodes.size()) - 1; i >= 0; --i)
        {
            const auto& n = snapshot.nodes[static_cast<size_t>(i)];
            const auto b  = getNodeBounds(n);
            if (b.contains(e.position))
            {
                selectedNodeId = n.id;
                draggingNodeId = n.id;
                dragOffset     = e.position - b.getPosition();

                if (onNodeSelected)
                    onNodeSelected(n.id, n.type, n.name);

                repaint();
                return;
            }
        }
    }

    void mouseMove(const juce::MouseEvent& e) override
    {
        lastMousePos = e.position;
        if (pendingFromId != -999)
            repaint();
    }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        lastMousePos = e.position;
        if (draggingNodeId >= 0)
        {
            for (auto& n : snapshot.nodes)
            {
                if (n.id == draggingNodeId)
                {
                    n.uiX = std::clamp(e.position.x - dragOffset.x, 96.0f, static_cast<float>(getWidth()) - 230.0f);
                    n.uiY = std::clamp(e.position.y - dragOffset.y, 16.0f, static_cast<float>(getHeight()) - 86.0f);
                    repaint();
                    break;
                }
            }
        }
    }

    void mouseUp(const juce::MouseEvent&) override
    {
        if (draggingNodeId >= 0)
        {
            for (const auto& n : snapshot.nodes)
            {
                if (n.id == draggingNodeId && onNodeMoved)
                {
                    onNodeMoved(n.id, n.uiX, n.uiY);
                    break;
                }
            }
            draggingNodeId = -1;
        }
    }

    bool keyPressed(const juce::KeyPress& key) override
    {
        if (key == juce::KeyPress::escapeKey)
        {
            pendingFromId = -999;
            repaint();
            if (onEscapePressed)
                onEscapePressed();
            return true;
        }
        if ((key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey) && selectedNodeId >= 0)
        {
            if (onNodeDeleteRequested)
                onNodeDeleteRequested(selectedNodeId);
            return true;
        }
        return false;
    }

private:
    static constexpr float NodeW = 148.0f;
    static constexpr float NodeH = 68.0f;

    void timerCallback() override
    {
        animPhase += 0.035f;
        if (animPhase >= 1.0f) animPhase -= 1.0f;
        if (isVisible())
            repaint();
    }

    juce::Rectangle<float> getInputJackBounds() const noexcept
    {
        return { 16.0f, static_cast<float>(getHeight()) * 0.5f - 28.0f, 66.0f, 56.0f };
    }

    juce::Rectangle<float> getOutputJackBounds() const noexcept
    {
        return { static_cast<float>(getWidth()) - 82.0f, static_cast<float>(getHeight()) * 0.5f - 28.0f, 66.0f, 56.0f };
    }

    static juce::Rectangle<float> getNodeBounds(const NodeSnapshot& n) noexcept
    {
        return { n.uiX, n.uiY, NodeW, NodeH };
    }

    juce::Point<float> getOutputPortPos(int nodeId) const noexcept
    {
        if (nodeId == 0)
        {
            const auto b = getInputJackBounds();
            return { b.getRight(), b.getCentreY() };
        }
        for (const auto& n : snapshot.nodes)
            if (n.id == nodeId)
            {
                const auto b = getNodeBounds(n);
                return { b.getRight(), b.getCentreY() };
            }
        return { 82.0f, static_cast<float>(getHeight()) * 0.5f };
    }

    juce::Point<float> getInputPortPos(int nodeId) const noexcept
    {
        if (nodeId == -1)
        {
            const auto b = getOutputJackBounds();
            return { b.getX(), b.getCentreY() };
        }
        for (const auto& n : snapshot.nodes)
            if (n.id == nodeId)
            {
                const auto b = getNodeBounds(n);
                return { b.getX(), b.getCentreY() };
            }
        return { static_cast<float>(getWidth()) - 82.0f, static_cast<float>(getHeight()) * 0.5f };
    }

    void drawPatchCable(juce::Graphics& g, juce::Point<float> p1, juce::Point<float> p2, float rmsLevel) const
    {
        const float dx = std::max(45.0f, std::abs(p2.x - p1.x) * 0.45f);
        juce::Path path;
        path.startNewSubPath(p1);
        path.cubicTo(p1.x + dx, p1.y, p2.x - dx, p2.y, p2.x, p2.y);

        const float glow = std::clamp(rmsLevel * 3.0f, 0.0f, 1.0f);
        g.setColour(juce::Colour(0xFF4ADEDE).withAlpha(0.35f + glow * 0.55f));
        g.strokePath(path, juce::PathStrokeType(2.4f + glow * 1.4f));

        if (glow > 0.02f)
        {
            const auto pt = path.getPointAlongPath(path.getLength() * animPhase);
            g.setColour(juce::Colours::white);
            g.fillEllipse(pt.x - 3.0f, pt.y - 3.0f, 6.0f, 6.0f);
        }
    }

    static void drawIoJack(juce::Graphics& g, juce::Rectangle<float> b,
                           const juce::String& label, bool hasIn, bool hasOut, float rms)
    {
        g.setColour(juce::Colour(0xFF161D29));
        g.fillRoundedRectangle(b, 8.0f);
        g.setColour(juce::Colour(0xFF33425B));
        g.drawRoundedRectangle(b, 8.0f, 1.4f);

        g.setColour(juce::Colours::white);
        g.setFont(juce::FontOptions(10.5f, juce::Font::bold));
        g.drawText(label, b, juce::Justification::centred, false);

        const float meter = std::clamp(rms * 2.5f, 0.0f, 1.0f);
        g.setColour(juce::Colour(0xFF4BE3B0).withAlpha(0.25f + meter * 0.75f));
        if (hasIn)
            g.fillEllipse(b.getX() - 6.0f, b.getCentreY() - 6.0f, 12.0f, 12.0f);
        if (hasOut)
            g.fillEllipse(b.getRight() - 6.0f, b.getCentreY() - 6.0f, 12.0f, 12.0f);
    }

    void drawReverbBlock(juce::Graphics& g, const NodeSnapshot& n) const
    {
        const auto b = getNodeBounds(n);
        NodeThemeLookAndFeel lnf;
        const auto theme = getThemeForNodeType(n.type);
        lnf.setTheme(theme);

        const bool isSelected = (n.id == selectedNodeId);
        const float rms       = levelProvider ? levelProvider(n.id) : 0.0f;
        const float pulse     = std::clamp(rms * 2.4f, 0.0f, 1.0f);

        g.setColour(lnf.getCardBgColour());
        g.fillRoundedRectangle(b, 8.0f);

        g.setColour(isSelected ? juce::Colours::white : lnf.getAccentColour().withAlpha(0.65f + pulse * 0.35f));
        g.drawRoundedRectangle(b, 8.0f, isSelected ? 2.2f : 1.4f);

        g.setColour(lnf.getAccentColour());
        g.setFont(juce::FontOptions(9.5f, juce::Font::bold));
        g.drawText(getThemeBadgeText(theme), b.reduced(10, 6).removeFromTop(14), juce::Justification::centredLeft, false);

        g.setColour(juce::Colours::white);
        g.setFont(juce::FontOptions(12.5f, juce::Font::bold));
        g.drawText(n.name, b.reduced(10, 6).withTrimmedTop(16), juce::Justification::centredLeft, true);

        // Input & Output Ports
        g.setColour(lnf.getAccentColour());
        g.fillEllipse(b.getX() - 6.0f, b.getCentreY() - 6.0f, 12.0f, 12.0f);
        g.fillEllipse(b.getRight() - 6.0f, b.getCentreY() - 6.0f, 12.0f, 12.0f);
    }

    GraphSnapshot             snapshot;
    std::function<float(int)> levelProvider;

    int                selectedNodeId = -1;
    int                draggingNodeId = -1;
    int                pendingFromId  = -999;
    juce::Point<float> dragOffset;
    juce::Point<float> lastMousePos;
    float              animPhase      = 0.0f;
};

} // namespace Everyverb
