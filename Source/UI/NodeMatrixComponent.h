#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "../DSP/DynamicReverbGraph.h"
#include "../State/EveryverbState.h"
#include "NodeThemeLookAndFeel.h"
#include "NodeInspectorPanel.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <unordered_map>
#include <vector>

namespace Everyverb
{

class NodeMatrixComponent : public juce::Component,
                            private juce::Timer
{
public:
    using ParamDescriptorList = std::vector<NodeInspectorPanel::ParamDescriptor>;

    std::function<void(int nodeId, ReverbNodeType type, const juce::String& name)> onNodeSelected;
    std::function<void(int nodeId)>                                                onNodeDeleteRequested;
    std::function<void(int nodeId, float newX, float newY)>                        onNodeMoved;
    std::function<bool(int fromId, int toId)>                                      onCableConnectRequested;
    std::function<void(int fromId, int toId)>                                      onCableDisconnectRequested;
    std::function<void(int nodeId, int paramId, float newValue)>                   onNodeParamChanged;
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
        draggingKnob   = {};
        refreshCachedDescriptors();
        repaint();
    }

    void setLevelProvider(std::function<float(int)> provider)
    {
        levelProvider = std::move(provider);
    }

    void setDescriptorProvider(std::function<ParamDescriptorList(int)> provider)
    {
        descriptorProvider = std::move(provider);
        refreshCachedDescriptors();
        repaint();
    }

    void setSelectedNodeId(int nodeId)
    {
        selectedNodeId = nodeId;
        repaint();
    }

    void updateNodeParameterValue(int nodeId, int paramId, float normalizedValue)
    {
        const float clamped = std::clamp(normalizedValue, 0.0f, 1.0f);
        for (auto& n : snapshot.nodes)
        {
            if (n.id == nodeId)
            {
                n.normalizedParams[paramId] = clamped;
                break;
            }
        }

        auto it = cachedDescriptors.find(nodeId);
        if (it != cachedDescriptors.end())
        {
            for (auto& d : it->second)
            {
                if (d.paramId == paramId)
                {
                    d.normalizedValue = clamped;
                    break;
                }
            }
        }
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

        // Modular Reverb Blocks with inline mini-knobs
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

        // Check inline mini-knobs or node header/body selection & drag start (top-most Z order first)
        for (int i = static_cast<int>(snapshot.nodes.size()) - 1; i >= 0; --i)
        {
            const auto& n = snapshot.nodes[static_cast<size_t>(i)];
            const auto b  = getNodeBounds(n);
            if (!b.contains(e.position))
                continue;

            selectedNodeId = n.id;
            if (onNodeSelected)
                onNodeSelected(n.id, n.type, n.name);

            // Check if user clicked inside one of the node's inline mini-knobs
            const auto hitKnob = hitTestMiniKnob(n, e.position);
            if (hitKnob.nodeId >= 0)
            {
                draggingKnob            = hitKnob;
                draggingKnob.startY     = e.position.y;
                draggingKnob.startValue = hitKnob.currentValue;
                repaint();
                return;
            }

            // Otherwise drag the node card itself
            draggingNodeId = n.id;
            dragOffset     = e.position - b.getPosition();
            repaint();
            return;
        }
    }

    void mouseDoubleClick(const juce::MouseEvent& e) override
    {
        for (int i = static_cast<int>(snapshot.nodes.size()) - 1; i >= 0; --i)
        {
            const auto& n = snapshot.nodes[static_cast<size_t>(i)];
            if (!getNodeBounds(n).contains(e.position))
                continue;

            const auto hitKnob = hitTestMiniKnob(n, e.position);
            if (hitKnob.nodeId >= 0)
            {
                const float defaultVal = 0.5f;
                updateNodeParameterValue(hitKnob.nodeId, hitKnob.paramId, defaultVal);
                if (onNodeParamChanged)
                    onNodeParamChanged(hitKnob.nodeId, hitKnob.paramId, defaultVal);
                return;
            }
        }
    }

    void mouseMove(const juce::MouseEvent& e) override
    {
        lastMousePos = e.position;
        if (pendingFromId != -999)
        {
            repaint();
            return;
        }

        HoveredKnob nextHover;
        for (int i = static_cast<int>(snapshot.nodes.size()) - 1; i >= 0; --i)
        {
            const auto& n = snapshot.nodes[static_cast<size_t>(i)];
            if (getNodeBounds(n).contains(e.position))
            {
                const auto hit = hitTestMiniKnob(n, e.position);
                if (hit.nodeId >= 0)
                {
                    nextHover.nodeId  = hit.nodeId;
                    nextHover.paramId = hit.paramId;
                }
                break;
            }
        }

        if (nextHover.nodeId != hoveredKnob.nodeId || nextHover.paramId != hoveredKnob.paramId)
        {
            hoveredKnob = nextHover;
            repaint();
        }
    }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        lastMousePos = e.position;

        if (draggingKnob.nodeId >= 0)
        {
            const float sensitivity = e.mods.isShiftDown() ? 0.0022f : 0.0075f;
            const float deltaY      = draggingKnob.startY - e.position.y;
            const float newVal      = std::clamp(draggingKnob.startValue + deltaY * sensitivity, 0.0f, 1.0f);

            updateNodeParameterValue(draggingKnob.nodeId, draggingKnob.paramId, newVal);
            if (onNodeParamChanged)
                onNodeParamChanged(draggingKnob.nodeId, draggingKnob.paramId, newVal);
            return;
        }

        if (draggingNodeId >= 0)
        {
            for (auto& n : snapshot.nodes)
            {
                if (n.id == draggingNodeId)
                {
                    const float cardW = getNodeWidth(n);
                    const float maxX  = std::max(96.0f, static_cast<float>(getWidth()) - cardW - 92.0f);
                    const float maxY  = std::max(16.0f, static_cast<float>(getHeight()) - NodeH - 16.0f);
                    n.uiX = std::clamp(e.position.x - dragOffset.x, 96.0f, maxX);
                    n.uiY = std::clamp(e.position.y - dragOffset.y, 16.0f, maxY);
                    repaint();
                    break;
                }
            }
        }
    }

    void mouseUp(const juce::MouseEvent&) override
    {
        if (draggingKnob.nodeId >= 0)
        {
            draggingKnob = {};
            repaint();
        }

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
            draggingKnob  = {};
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
    static constexpr float HeaderH = 24.0f;
    static constexpr float NodeH   = 114.0f;

    struct MiniKnobDragState
    {
        int   nodeId       = -1;
        int   paramId      = -1;
        float startY       = 0.0f;
        float startValue   = 0.5f;
        float currentValue = 0.5f;
    };

    struct HoveredKnob
    {
        int nodeId  = -1;
        int paramId = -1;
    };

    void timerCallback() override
    {
        animPhase += 0.035f;
        if (animPhase >= 1.0f) animPhase -= 1.0f;
        if (isVisible())
            repaint();
    }

    void refreshCachedDescriptors()
    {
        cachedDescriptors.clear();
        for (const auto& n : snapshot.nodes)
        {
            ParamDescriptorList list;
            if (descriptorProvider)
                list = descriptorProvider(n.id);

            if (list.empty())
            {
                // Fallback descriptors if provider not yet attached
                for (const auto& [pid, val] : n.normalizedParams)
                    list.push_back({ pid, "P" + juce::String(pid + 1), val, nullptr });
                std::sort(list.begin(), list.end(),
                          [](const auto& a, const auto& b) { return a.paramId < b.paramId; });
            }
            else
            {
                for (auto& d : list)
                {
                    auto it = n.normalizedParams.find(d.paramId);
                    if (it != n.normalizedParams.end())
                        d.normalizedValue = it->second;
                }
            }

            cachedDescriptors[n.id] = std::move(list);
        }
    }

    float getNodeWidth(const NodeSnapshot& n) const noexcept
    {
        auto it = cachedDescriptors.find(n.id);
        const size_t count = (it != cachedDescriptors.end()) ? it->second.size() : n.normalizedParams.size();
        return (count > 4) ? 312.0f : 236.0f;
    }

    juce::Rectangle<float> getNodeBounds(const NodeSnapshot& n) const noexcept
    {
        return { n.uiX, n.uiY, getNodeWidth(n), NodeH };
    }

    juce::Rectangle<float> getInputJackBounds() const noexcept
    {
        return { 16.0f, static_cast<float>(getHeight()) * 0.5f - 28.0f, 66.0f, 56.0f };
    }

    juce::Rectangle<float> getOutputJackBounds() const noexcept
    {
        return { static_cast<float>(getWidth()) - 82.0f, static_cast<float>(getHeight()) * 0.5f - 28.0f, 66.0f, 56.0f };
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

    MiniKnobDragState hitTestMiniKnob(const NodeSnapshot& n, juce::Point<float> pt) const
    {
        auto it = cachedDescriptors.find(n.id);
        if (it == cachedDescriptors.end() || it->second.empty())
            return {};

        const auto& params = it->second;
        const auto cardBounds = getNodeBounds(n);
        auto knobArea = cardBounds.withTrimmedTop(HeaderH + 4.0f).reduced(8.0f, 4.0f);
        const float cellW = knobArea.getWidth() / static_cast<float>(params.size());

        for (size_t idx = 0; idx < params.size(); ++idx)
        {
            auto cell = knobArea.removeFromLeft(cellW);
            if (cell.contains(pt))
            {
                MiniKnobDragState state;
                state.nodeId       = n.id;
                state.paramId      = params[idx].paramId;
                state.currentValue = params[idx].normalizedValue;
                return state;
            }
        }
        return {};
    }

    void drawPatchCable(juce::Graphics& g, juce::Point<float> p1, juce::Point<float> p2, float rmsLevel) const
    {
        const float dx = std::max(45.0f, std::abs(p2.x - p1.x) * 0.45f);
        juce::Path path;
        path.startNewSubPath(p1);
        path.cubicTo(p1.x + dx, p1.y, p2.x - dx, p2.y, p2.x, p2.y);

        const float glow = std::clamp(rmsLevel * 3.0f, 0.0f, 1.0f);
        juce::ColourGradient cableGrad(juce::Colour(0xFF38BDF8).withAlpha(0.42f + glow * 0.50f), p1,
                                       juce::Colour(0xFF4BE3B0).withAlpha(0.42f + glow * 0.50f), p2, false);
        g.setGradientFill(cableGrad);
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

    static juce::String abbreviateLabel(const juce::String& label)
    {
        if (label.length() <= 8)
            return label;
        if (label == "Vowel Sweep")  return "Sweep";
        if (label == "Formant Mix")  return "Formant";
        if (label == "Gate Release") return "Release";
        if (label == "Gate Thresh")  return "Thresh";
        if (label == "Orbit Depth")  return "Depth";
        return label.substring(0, 8);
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

        // 1. Engine-specific procedural material background + border
        lnf.drawCardSurface(g, b, isSelected, pulse, 9.0f);

        // 2. Top Header Bar (Engine Badge + Node Name)
        auto header = b.withHeight(HeaderH).reduced(10.0f, 2.0f);
        const auto badgeText = getThemeBadgeText(theme);
        const float badgeW   = juce::jmin(72.0f, static_cast<float>(badgeText.length()) * 6.5f + 12.0f);
        auto badgeArea       = header.removeFromLeft(badgeW).reduced(0.0f, 2.0f);

        g.setColour(lnf.getAccentColour().withAlpha(0.16f));
        g.fillRoundedRectangle(badgeArea, 4.0f);
        g.setColour(lnf.getAccentColour());
        g.setFont(juce::FontOptions(8.8f, juce::Font::bold));
        g.drawText(badgeText, badgeArea, juce::Justification::centred, false);

        header.removeFromLeft(6.0f);
        g.setColour(juce::Colours::white);
        g.setFont(juce::FontOptions(11.5f, juce::Font::bold));
        g.drawText(n.name, header, juce::Justification::centredLeft, true);

        // 3. Inline Mini-Knobs Row
        auto it = cachedDescriptors.find(n.id);
        if (it != cachedDescriptors.end() && !it->second.empty())
        {
            const auto& params = it->second;
            auto knobArea = b.withTrimmedTop(HeaderH + 4.0f).reduced(8.0f, 4.0f);
            const float cellW = knobArea.getWidth() / static_cast<float>(params.size());

            constexpr float startAngle = juce::MathConstants<float>::pi * 1.25f;
            constexpr float endAngle   = juce::MathConstants<float>::pi * 2.75f;

            for (size_t idx = 0; idx < params.size(); ++idx)
            {
                const auto& desc = params[idx];
                auto cell = knobArea.removeFromLeft(cellW).reduced(1.5f, 0.0f);

                const bool isActive = (draggingKnob.nodeId == n.id && draggingKnob.paramId == desc.paramId)
                                   || (hoveredKnob.nodeId == n.id && hoveredKnob.paramId == desc.paramId);

                auto topLabelRect = cell.removeFromTop(13.0f);
                auto botValueRect = cell.removeFromBottom(13.0f);

                // Parameter Name above mini-knob
                g.setColour(isActive ? juce::Colours::white : juce::Colour(0xFFCBD5E1));
                g.setFont(juce::FontOptions(8.8f, juce::Font::bold));
                g.drawText(abbreviateLabel(desc.label), topLabelRect, juce::Justification::centred, false);

                // Rotary Mini-Knob
                const float dialSize = juce::jmin(cell.getWidth(), cell.getHeight(), 38.0f);
                auto dialRect = cell.withSizeKeepingCentre(dialSize, dialSize);
                lnf.drawRotaryKnobVisual(g, dialRect, desc.normalizedValue, startAngle, endAngle, isActive);

                // Formatted Value Readout below mini-knob
                const juce::String valStr = desc.formatter
                                                ? desc.formatter(desc.normalizedValue)
                                                : (juce::String(juce::roundToInt(desc.normalizedValue * 100.0f)) + "%");
                g.setColour(isActive ? lnf.getSecondaryAccentColour() : lnf.getAccentColour());
                g.setFont(juce::FontOptions(8.8f, juce::Font::bold));
                g.drawText(valStr, botValueRect, juce::Justification::centred, false);
            }
        }

        // 4. Left Input & Right Output Patch Jacks
        g.setColour(lnf.getAccentColour());
        g.fillEllipse(b.getX() - 6.0f, b.getCentreY() - 6.0f, 12.0f, 12.0f);
        g.fillEllipse(b.getRight() - 6.0f, b.getCentreY() - 6.0f, 12.0f, 12.0f);
        g.setColour(juce::Colour(0xFF0B0E14));
        g.fillEllipse(b.getX() - 2.5f, b.getCentreY() - 2.5f, 5.0f, 5.0f);
        g.fillEllipse(b.getRight() - 2.5f, b.getCentreY() - 2.5f, 5.0f, 5.0f);
    }

    GraphSnapshot                                  snapshot;
    std::unordered_map<int, ParamDescriptorList>   cachedDescriptors;
    std::function<float(int)>                      levelProvider;
    std::function<ParamDescriptorList(int)>        descriptorProvider;

    int                selectedNodeId = -1;
    int                draggingNodeId = -1;
    int                pendingFromId  = -999;
    MiniKnobDragState  draggingKnob;
    HoveredKnob        hoveredKnob;
    juce::Point<float> dragOffset;
    juce::Point<float> lastMousePos;
    float              animPhase      = 0.0f;
};

} // namespace Everyverb
