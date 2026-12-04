#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "../DSP/NodeFactory.h"
#include "../DSP/ModulationMatrix.h"
#include "../DSP/StepVerbNode.h"
#include <array>
#include <map>
#include <vector>

namespace Everyverb
{

namespace ParamIDs
{
    inline constexpr const char* dryWetMix       = "dryWetMix";
    inline constexpr const char* globalFeedback  = "globalFeedback";
    inline constexpr const char* outputGainDb    = "outputGainDb";

    inline constexpr const char* lfo1Rate        = "lfo1Rate";
    inline constexpr const char* lfo1Shape       = "lfo1Shape";
    inline constexpr const char* lfo2Rate        = "lfo2Rate";
    inline constexpr const char* lfo2Shape       = "lfo2Shape";

    inline constexpr const char* duckThresholdDb = "duckThresholdDb";
    inline constexpr const char* duckAttackMs    = "duckAttackMs";
    inline constexpr const char* duckReleaseMs   = "duckReleaseMs";
    inline constexpr const char* duckAmount      = "duckAmount";

    inline constexpr const char* macro1          = "macro1";
    inline constexpr const char* macro2          = "macro2";
    inline constexpr const char* macro3          = "macro3";
    inline constexpr const char* macro4          = "macro4";
    inline constexpr const char* macro5          = "macro5";
    inline constexpr const char* macro6          = "macro6";
    inline constexpr const char* macro7          = "macro7";
    inline constexpr const char* macro8          = "macro8";

    inline constexpr std::array<const char*, 8> allMacros {
        macro1, macro2, macro3, macro4, macro5, macro6, macro7, macro8
    };
}

namespace StateIDs
{
    inline const juce::Identifier rootState     { "EVERYVERB_STATE" };
    inline const juce::Identifier graphNode     { "MODULAR_GRAPH" };
    inline const juce::Identifier nodeItem      { "NODE" };
    inline const juce::Identifier paramItem     { "PARAM" };
    inline const juce::Identifier stepItem      { "STEP" };
    inline const juce::Identifier cableItem     { "CABLE" };
    inline const juce::Identifier modRouteItem  { "MOD_ROUTE" };
}

struct NodeSnapshot
{
    int                  id   = -1;
    ReverbNodeType       type = ReverbNodeType::Hall;
    juce::String         name;
    float                uiX  = 240.0f;
    float                uiY  = 160.0f;
    std::map<int, float> normalizedParams;

    bool                                        hasStepPattern = false;
    std::array<float, StepVerbNode::NumSteps>   stepGates {};
    std::array<float, StepVerbNode::NumSteps>   stepSemitones {};
};

struct CableSnapshot
{
    int fromNodeId = -1;
    int toNodeId   = -1;
};

struct NodeModRoute
{
    int       slotIndex     = 1;
    ModSource source        = ModSource::None;
    int       targetNodeId  = -1;
    int       targetParamId = -1;
    float     depth         = 0.0f;
    bool      enabled       = false;
};

struct GraphSnapshot
{
    std::vector<NodeSnapshot>  nodes;
    std::vector<CableSnapshot> cables;
    std::vector<NodeModRoute>  modRoutes;
};

//==============================================================================
class EveryverbState
{
public:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
    {
        std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { ParamIDs::dryWetMix, 1 },
            "Dry/Wet Mix",
            juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f),
            0.35f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { ParamIDs::globalFeedback, 1 },
            "Global Feedback",
            juce::NormalisableRange<float>(0.0f, 0.95f, 0.001f),
            0.0f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { ParamIDs::outputGainDb, 1 },
            "Output Gain",
            juce::NormalisableRange<float>(-24.0f, 12.0f, 0.1f),
            0.0f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { ParamIDs::lfo1Rate, 1 },
            "LFO 1 Rate",
            juce::NormalisableRange<float>(0.05f, 20.0f, 0.01f, 0.45f),
            0.50f));

        params.push_back(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID { ParamIDs::lfo1Shape, 1 },
            "LFO 1 Shape",
            juce::StringArray { "Sine", "Triangle", "Saw Up", "Square", "S&H" },
            0));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { ParamIDs::lfo2Rate, 1 },
            "LFO 2 Rate",
            juce::NormalisableRange<float>(0.05f, 20.0f, 0.01f, 0.45f),
            2.40f));

        params.push_back(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID { ParamIDs::lfo2Shape, 1 },
            "LFO 2 Shape",
            juce::StringArray { "Sine", "Triangle", "Saw Up", "Square", "S&H" },
            1));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { ParamIDs::duckThresholdDb, 1 },
            "Ducking Threshold",
            juce::NormalisableRange<float>(-48.0f, 0.0f, 0.1f),
            -24.0f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { ParamIDs::duckAttackMs, 1 },
            "Ducking Attack",
            juce::NormalisableRange<float>(1.0f, 100.0f, 0.1f),
            8.0f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { ParamIDs::duckReleaseMs, 1 },
            "Ducking Release",
            juce::NormalisableRange<float>(20.0f, 1000.0f, 1.0f),
            180.0f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { ParamIDs::duckAmount, 1 },
            "Ducking Amount",
            juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f),
            0.0f));

        for (int m = 0; m < 8; ++m)
        {
            params.push_back(std::make_unique<juce::AudioParameterFloat>(
                juce::ParameterID { ParamIDs::allMacros[static_cast<size_t>(m)], 1 },
                "Macro " + juce::String(m + 1),
                juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f),
                0.0f));
        }

        return { params.begin(), params.end() };
    }

    static juce::ValueTree serializeGraph(const GraphSnapshot& snapshot)
    {
        juce::ValueTree graphTree(StateIDs::graphNode);

        for (const auto& node : snapshot.nodes)
        {
            juce::ValueTree nodeTree(StateIDs::nodeItem);
            nodeTree.setProperty("id",   node.id, nullptr);
            nodeTree.setProperty("type", static_cast<int>(node.type), nullptr);
            nodeTree.setProperty("name", node.name, nullptr);
            nodeTree.setProperty("uiX",  node.uiX, nullptr);
            nodeTree.setProperty("uiY",  node.uiY, nullptr);

            for (const auto& [paramId, val] : node.normalizedParams)
            {
                juce::ValueTree pTree(StateIDs::paramItem);
                pTree.setProperty("id",  paramId, nullptr);
                pTree.setProperty("val", val, nullptr);
                nodeTree.appendChild(pTree, nullptr);
            }

            if (node.hasStepPattern)
            {
                nodeTree.setProperty("hasSteps", true, nullptr);
                for (int s = 0; s < StepVerbNode::NumSteps; ++s)
                {
                    juce::ValueTree sTree(StateIDs::stepItem);
                    sTree.setProperty("idx",  s, nullptr);
                    sTree.setProperty("gate", node.stepGates[static_cast<size_t>(s)], nullptr);
                    sTree.setProperty("semi", node.stepSemitones[static_cast<size_t>(s)], nullptr);
                    nodeTree.appendChild(sTree, nullptr);
                }
            }

            graphTree.appendChild(nodeTree, nullptr);
        }

        for (const auto& cable : snapshot.cables)
        {
            juce::ValueTree cTree(StateIDs::cableItem);
            cTree.setProperty("from", cable.fromNodeId, nullptr);
            cTree.setProperty("to",   cable.toNodeId, nullptr);
            graphTree.appendChild(cTree, nullptr);
        }

        for (const auto& r : snapshot.modRoutes)
        {
            juce::ValueTree rTree(StateIDs::modRouteItem);
            rTree.setProperty("slot",    r.slotIndex, nullptr);
            rTree.setProperty("source",  static_cast<int>(r.source), nullptr);
            rTree.setProperty("node",    r.targetNodeId, nullptr);
            rTree.setProperty("param",   r.targetParamId, nullptr);
            rTree.setProperty("depth",   r.depth, nullptr);
            rTree.setProperty("enabled", r.enabled, nullptr);
            graphTree.appendChild(rTree, nullptr);
        }

        return graphTree;
    }

    static GraphSnapshot deserializeGraph(const juce::ValueTree& graphTree)
    {
        GraphSnapshot snapshot;
        if (!graphTree.isValid() || !graphTree.hasType(StateIDs::graphNode))
            return snapshot;

        for (int i = 0; i < graphTree.getNumChildren(); ++i)
        {
            const auto child = graphTree.getChild(i);

            if (child.hasType(StateIDs::nodeItem))
            {
                NodeSnapshot node;
                node.id   = child.getProperty("id", -1);
                node.type = static_cast<ReverbNodeType>(static_cast<int>(child.getProperty("type", 0)));
                node.name = child.getProperty("name", "Reverb").toString();
                node.uiX  = child.getProperty("uiX", 240.0f);
                node.uiY  = child.getProperty("uiY", 160.0f);
                node.hasStepPattern = child.getProperty("hasSteps", false);

                for (int c = 0; c < child.getNumChildren(); ++c)
                {
                    const auto sub = child.getChild(c);
                    if (sub.hasType(StateIDs::paramItem))
                    {
                        const int pid   = sub.getProperty("id", 0);
                        const float val = sub.getProperty("val", 0.5f);
                        node.normalizedParams[pid] = val;
                    }
                    else if (sub.hasType(StateIDs::stepItem))
                    {
                        const int idx = sub.getProperty("idx", -1);
                        if (idx >= 0 && idx < StepVerbNode::NumSteps)
                        {
                            node.stepGates[static_cast<size_t>(idx)]     = sub.getProperty("gate", 1.0f);
                            node.stepSemitones[static_cast<size_t>(idx)] = sub.getProperty("semi", 0.0f);
                        }
                    }
                }
                snapshot.nodes.push_back(std::move(node));
            }
            else if (child.hasType(StateIDs::cableItem))
            {
                snapshot.cables.push_back({
                    child.getProperty("from", -1),
                    child.getProperty("to", -1)
                });
            }
            else if (child.hasType(StateIDs::modRouteItem))
            {
                NodeModRoute r;
                r.slotIndex     = child.getProperty("slot", 1);
                r.source        = static_cast<ModSource>(static_cast<int>(child.getProperty("source", 0)));
                r.targetNodeId  = child.getProperty("node", -1);
                r.targetParamId = child.getProperty("param", -1);
                r.depth         = child.getProperty("depth", 0.0f);
                r.enabled       = child.getProperty("enabled", false);
                snapshot.modRoutes.push_back(r);
            }
        }

        return snapshot;
    }
};

} // namespace Everyverb
