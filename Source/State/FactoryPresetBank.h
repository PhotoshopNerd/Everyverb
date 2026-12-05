#pragma once
#include "EveryverbState.h"
#include "../DSP/ChoirVerbNode.h"
#include "../DSP/OttVerbNode.h"
#include "../DSP/OrbitVerbNode.h"
#include "../DSP/StepVerbNode.h"
#include <array>
#include <string>
#include <vector>

namespace Everyverb
{

struct FactoryPresetEntry
{
    juce::String   id;
    juce::String   name;
    juce::String   category;
    juce::String   eraTag;
    ReverbNodeType primaryEngine = ReverbNodeType::Hall;

    float dryWetMix      = 0.35f;
    float globalFeedback = 0.0f;
    float outputGainDb   = 0.0f;

    GraphSnapshot graph;
};

class FactoryPresetBuilder
{
public:
    static FactoryPresetEntry makeChoir(const juce::String& id,
                                        const juce::String& name,
                                        const juce::String& era,
                                        float decay, float shimmer, float vowel,
                                        float sweep, float fMix, float damp,
                                        float mix = 0.42f, float fb = 0.0f)
    {
        FactoryPresetEntry e;
        e.id = id;
        e.name = name;
        e.category = "Choir-Verb";
        e.eraTag = era;
        e.primaryEngine = ReverbNodeType::ChoirVerb;
        e.dryWetMix = mix;
        e.globalFeedback = fb;

        NodeSnapshot node;
        node.id   = 1;
        node.type = ReverbNodeType::ChoirVerb;
        node.name = "Choir-Verb";
        node.uiX  = 340.0f;
        node.uiY  = 175.0f;
        node.normalizedParams[ChoirVerbNode::Decay]      = decay;
        node.normalizedParams[ChoirVerbNode::Shimmer]    = shimmer;
        node.normalizedParams[ChoirVerbNode::Vowel]      = vowel;
        node.normalizedParams[ChoirVerbNode::VowelSweep] = sweep;
        node.normalizedParams[ChoirVerbNode::FormantMix] = fMix;
        node.normalizedParams[ChoirVerbNode::Damping]    = damp;

        e.graph.nodes.push_back(std::move(node));
        e.graph.cables.push_back({ 0, 1 });
        e.graph.cables.push_back({ 1, -1 });
        return e;
    }

    static FactoryPresetEntry makeOtt(const juce::String& id,
                                      const juce::String& name,
                                      const juce::String& era,
                                      float decay, float ottDepth, float hold,
                                      float release, float thresh, float tone,
                                      float mix = 0.40f, float fb = 0.0f)
    {
        FactoryPresetEntry e;
        e.id = id;
        e.name = name;
        e.category = "OTT-Verb";
        e.eraTag = era;
        e.primaryEngine = ReverbNodeType::OttVerb;
        e.dryWetMix = mix;
        e.globalFeedback = fb;

        NodeSnapshot node;
        node.id   = 1;
        node.type = ReverbNodeType::OttVerb;
        node.name = "OTT-Verb";
        node.uiX  = 340.0f;
        node.uiY  = 175.0f;
        node.normalizedParams[OttVerbNode::Decay]       = decay;
        node.normalizedParams[OttVerbNode::OttDepth]    = ottDepth;
        node.normalizedParams[OttVerbNode::GateHold]    = hold;
        node.normalizedParams[OttVerbNode::GateRelease] = release;
        node.normalizedParams[OttVerbNode::GateThresh]  = thresh;
        node.normalizedParams[OttVerbNode::Tone]        = tone;

        e.graph.nodes.push_back(std::move(node));
        e.graph.cables.push_back({ 0, 1 });
        e.graph.cables.push_back({ 1, -1 });
        return e;
    }

    static FactoryPresetEntry makeOrbit(const juce::String& id,
                                        const juce::String& name,
                                        const juce::String& era,
                                        float tapeTime, float tapeFb, float cathDecay,
                                        float orbitRate, float orbitDepth, float evMix,
                                        float mix = 0.38f, float fb = 0.0f)
    {
        FactoryPresetEntry e;
        e.id = id;
        e.name = name;
        e.category = "Orbit-Verb";
        e.eraTag = era;
        e.primaryEngine = ReverbNodeType::OrbitVerb;
        e.dryWetMix = mix;
        e.globalFeedback = fb;

        NodeSnapshot node;
        node.id   = 1;
        node.type = ReverbNodeType::OrbitVerb;
        node.name = "Orbit-Verb";
        node.uiX  = 340.0f;
        node.uiY  = 175.0f;
        node.normalizedParams[OrbitVerbNode::TapeTime]       = tapeTime;
        node.normalizedParams[OrbitVerbNode::TapeFeedback]   = tapeFb;
        node.normalizedParams[OrbitVerbNode::CathedralDecay] = cathDecay;
        node.normalizedParams[OrbitVerbNode::OrbitRate]      = orbitRate;
        node.normalizedParams[OrbitVerbNode::OrbitDepth]     = orbitDepth;
        node.normalizedParams[OrbitVerbNode::EchoVerbMix]    = evMix;

        e.graph.nodes.push_back(std::move(node));
        e.graph.cables.push_back({ 0, 1 });
        e.graph.cables.push_back({ 1, -1 });
        return e;
    }

    static FactoryPresetEntry makeStep(const juce::String& id,
                                       const juce::String& name,
                                       const juce::String& era,
                                       float size, float freeze, float rate,
                                       float chop, float pitchSeq, float tone,
                                       const std::array<float, 16>& gates,
                                       const std::array<float, 16>& semis,
                                       float mix = 0.44f, float fb = 0.0f)
    {
        FactoryPresetEntry e;
        e.id = id;
        e.name = name;
        e.category = "Step-Verb";
        e.eraTag = era;
        e.primaryEngine = ReverbNodeType::StepVerb;
        e.dryWetMix = mix;
        e.globalFeedback = fb;

        NodeSnapshot node;
        node.id   = 1;
        node.type = ReverbNodeType::StepVerb;
        node.name = "Step-Verb";
        node.uiX  = 340.0f;
        node.uiY  = 175.0f;
        node.normalizedParams[StepVerbNode::ChamberSize] = size;
        node.normalizedParams[StepVerbNode::Freeze]      = freeze;
        node.normalizedParams[StepVerbNode::StepRate]    = rate;
        node.normalizedParams[StepVerbNode::GateChop]    = chop;
        node.normalizedParams[StepVerbNode::PitchSeq]    = pitchSeq;
        node.normalizedParams[StepVerbNode::BrightTone]  = tone;
        node.hasStepPattern = true;
        node.stepGates      = gates;
        node.stepSemitones  = semis;

        e.graph.nodes.push_back(std::move(node));
        e.graph.cables.push_back({ 0, 1 });
        e.graph.cables.push_back({ 1, -1 });
        return e;
    }
};

//==============================================================================
class FactoryPresetBank
{
public:
    static const FactoryPresetBank& getInstance()
    {
        static const FactoryPresetBank instance;
        return instance;
    }

    const std::vector<FactoryPresetEntry>& getAllPresets() const noexcept { return presets; }

    std::vector<const FactoryPresetEntry*> getPresetsForEngine(ReverbNodeType type) const
    {
        std::vector<const FactoryPresetEntry*> result;
        for (const auto& p : presets)
            if (p.primaryEngine == type)
                result.push_back(&p);
        return result;
    }

    const FactoryPresetEntry* findById(const juce::String& id) const noexcept
    {
        for (const auto& p : presets)
            if (p.id == id)
                return &p;
        return nullptr;
    }

    static void applyGlobalsToAPVTS(const FactoryPresetEntry& entry,
                                    juce::AudioProcessorValueTreeState& apvts)
    {
        if (auto* p = apvts.getParameter(ParamIDs::dryWetMix))
            p->setValueNotifyingHost(p->convertTo0to1(entry.dryWetMix));
        if (auto* p = apvts.getParameter(ParamIDs::globalFeedback))
            p->setValueNotifyingHost(p->convertTo0to1(entry.globalFeedback));
        if (auto* p = apvts.getParameter(ParamIDs::outputGainDb))
            p->setValueNotifyingHost(p->convertTo0to1(entry.outputGainDb));
    }

private:
    FactoryPresetBank()
    {
        presets.reserve(145);
        populateChoirPresets();
        populateOttPresets();
        populateOrbitPresets();
        populateStepPresets();
        populateShowcaseRig();
    }

    void populateChoirPresets()
    {
        struct Spec { const char* name; const char* era; float d, sh, v, sw, fm, da, mix, fb; };
        constexpr std::array<Spec, 35> items {{
            { "1982 Blade Synth Choir",      "1982", 0.78f, 0.72f, 0.25f, 0.65f, 0.80f, 0.32f, 0.48f, 0.12f },
            { "Hagia Sophia Byzantine Chant","537 AD",0.88f, 0.42f, 0.18f, 0.40f, 0.85f, 0.38f, 0.52f, 0.15f },
            { "Apollo 1984 Shimmer",         "1984", 0.82f, 0.88f, 0.62f, 0.55f, 0.65f, 0.22f, 0.45f, 0.10f },
            { "Notre Dame Soprano Nave",     "1163", 0.85f, 0.55f, 0.50f, 0.70f, 0.78f, 0.28f, 0.46f, 0.08f },
            { "Mellotron M400 8-Voice",      "1970", 0.54f, 0.35f, 0.45f, 0.30f, 0.90f, 0.58f, 0.44f, 0.05f },
            { "Fairlight CMI Aah Pad",       "1979", 0.64f, 0.50f, 0.52f, 0.45f, 0.88f, 0.48f, 0.42f, 0.00f },
            { "King's College Evensong",     "1515", 0.80f, 0.48f, 0.35f, 0.60f, 0.74f, 0.30f, 0.44f, 0.06f },
            { "2001 Monolith Ligeti Cloud",  "1968", 0.92f, 0.68f, 0.75f, 0.85f, 0.92f, 0.26f, 0.58f, 0.22f },
            { "Sistine Chapel Tenor",        "1483", 0.76f, 0.38f, 0.28f, 0.52f, 0.80f, 0.34f, 0.42f, 0.05f },
            { "Vangelis CS-80 Brass Choir",  "1981", 0.74f, 0.64f, 0.48f, 0.78f, 0.75f, 0.36f, 0.45f, 0.10f },
            { "Cocteau Heaven Or Las Vegas", "1990", 0.72f, 0.82f, 0.82f, 0.72f, 0.70f, 0.20f, 0.48f, 0.12f },
            { "Gregorian Abbey Cloister",    "910 AD",0.70f, 0.25f, 0.12f, 0.35f, 0.82f, 0.45f, 0.40f, 0.04f },
            { "PPG Wave 2.2 Glass Choir",    "1982", 0.62f, 0.78f, 0.90f, 0.50f, 0.76f, 0.18f, 0.40f, 0.08f },
            { "Icelandic Lava Cavern",       "1993", 0.84f, 0.66f, 0.38f, 0.82f, 0.72f, 0.32f, 0.50f, 0.14f },
            { "Enya Watermark Cathedral",    "1988", 0.79f, 0.74f, 0.55f, 0.62f, 0.84f, 0.28f, 0.48f, 0.10f },
            { "Chartres Labyrinth Ooo",      "1220", 0.86f, 0.45f, 0.08f, 0.48f, 0.86f, 0.36f, 0.46f, 0.08f },
            { "D-50 Fantasia Bell Choir",    "1987", 0.66f, 0.85f, 0.88f, 0.42f, 0.68f, 0.16f, 0.42f, 0.06f },
            { "Westminster Abbey Triforium", "1245", 0.83f, 0.52f, 0.42f, 0.58f, 0.76f, 0.32f, 0.45f, 0.08f },
            { "Eventide H3000 Angelic",      "1988", 0.77f, 0.92f, 0.72f, 0.66f, 0.64f, 0.18f, 0.46f, 0.14f },
            { "St. Paul's Whispering Dome",  "1710", 0.89f, 0.60f, 0.65f, 0.74f, 0.78f, 0.25f, 0.50f, 0.16f },
            { "Korg M1 Universe Choir",      "1988", 0.60f, 0.58f, 0.50f, 0.40f, 0.85f, 0.35f, 0.40f, 0.00f },
            { "Tibet Monastic Overtone",     "1400", 0.75f, 0.30f, 0.05f, 0.55f, 0.92f, 0.52f, 0.46f, 0.12f },
            { "Solaris Ocean Formant",       "1972", 0.90f, 0.70f, 0.32f, 0.88f, 0.80f, 0.40f, 0.55f, 0.20f },
            { "Cologne Gothic Vault",        "1880", 0.84f, 0.56f, 0.46f, 0.62f, 0.75f, 0.30f, 0.44f, 0.08f },
            { "Emulator II Vocal Ensemble",  "1984", 0.56f, 0.42f, 0.54f, 0.36f, 0.88f, 0.50f, 0.38f, 0.00f },
            { "Aurora Borealis Shimmer",     "1997", 0.86f, 0.94f, 0.85f, 0.76f, 0.66f, 0.15f, 0.50f, 0.15f },
            { "Duomo di Milano Apse",        "1386", 0.82f, 0.50f, 0.40f, 0.54f, 0.78f, 0.32f, 0.44f, 0.08f },
            { "VP-330 Vocoder Strings",      "1979", 0.58f, 0.48f, 0.68f, 0.60f, 0.90f, 0.42f, 0.42f, 0.04f },
            { "Ely Cathedral Octagon",       "1322", 0.87f, 0.58f, 0.48f, 0.64f, 0.76f, 0.28f, 0.46f, 0.10f },
            { "Sigur Bowed Halo",            "1999", 0.88f, 0.86f, 0.60f, 0.80f, 0.74f, 0.24f, 0.52f, 0.18f },
            { "Canterbury Pilgrim Choir",    "1174", 0.78f, 0.44f, 0.30f, 0.50f, 0.80f, 0.36f, 0.42f, 0.06f },
            { "JD-800 Crystal Voices",       "1991", 0.68f, 0.80f, 0.92f, 0.58f, 0.72f, 0.16f, 0.42f, 0.08f },
            { "Salzburg Baroque Nave",       "1628", 0.72f, 0.46f, 0.52f, 0.48f, 0.76f, 0.30f, 0.38f, 0.04f },
            { "Deep Space Seraphim",         "2014", 0.95f, 0.90f, 0.58f, 0.84f, 0.82f, 0.22f, 0.56f, 0.24f },
            { "Chamber Choir Intimate",      "1965", 0.42f, 0.28f, 0.48f, 0.38f, 0.72f, 0.38f, 0.34f, 0.00f }
        }};

        for (size_t i = 0; i < items.size(); ++i)
        {
            const auto& s = items[i];
            presets.push_back(FactoryPresetBuilder::makeChoir(
                "choir_" + juce::String(static_cast<int>(i + 1)).paddedLeft('0', 2),
                s.name, s.era, s.d, s.sh, s.v, s.sw, s.fm, s.da, s.mix, s.fb));
        }
    }

    void populateOttPresets()
    {
        struct Spec { const char* name; const char* era; float dec, ott, hold, rel, thr, tone, mix, fb; };
        constexpr std::array<Spec, 35> items {{
            { "1981 Townhouse Stone Gate",   "1981", 0.68f, 0.72f, 0.38f, 0.16f, 0.44f, 0.76f, 0.42f, 0.00f },
            { "1984 Purple Rain Snare Slam", "1984", 0.74f, 0.85f, 0.42f, 0.18f, 0.42f, 0.84f, 0.46f, 0.04f },
            { "1986 AMS RMX16 NonLin OTT",   "1986", 0.70f, 0.80f, 0.34f, 0.12f, 0.46f, 0.80f, 0.44f, 0.00f },
            { "1987 Def Hysteria Arena",     "1987", 0.82f, 0.88f, 0.48f, 0.24f, 0.40f, 0.86f, 0.48f, 0.06f },
            { "2012 Dubstep Snare Cannon",   "2012", 0.62f, 0.96f, 0.28f, 0.10f, 0.48f, 0.92f, 0.45f, 0.00f },
            { "1983 Power Station Plate",    "1983", 0.76f, 0.68f, 0.44f, 0.26f, 0.42f, 0.74f, 0.40f, 0.00f },
            { "1985 Miami Vice Tom Bomb",    "1985", 0.78f, 0.82f, 0.50f, 0.20f, 0.40f, 0.78f, 0.46f, 0.04f },
            { "1988 Stadium Claps Smash",    "1988", 0.80f, 0.90f, 0.40f, 0.15f, 0.44f, 0.88f, 0.44f, 0.00f },
            { "2016 Hyperpop Hyper-Plate",   "2016", 0.66f, 0.98f, 0.22f, 0.08f, 0.50f, 0.95f, 0.42f, 0.00f },
            { "1982 Lexicon 224X Inverse",   "1982", 0.72f, 0.74f, 0.36f, 0.22f, 0.45f, 0.72f, 0.42f, 0.00f },
            { "1989 Janet Rhythm Gate",      "1989", 0.64f, 0.84f, 0.30f, 0.12f, 0.48f, 0.82f, 0.40f, 0.00f },
            { "1991 Nevermind Room Crush",   "1991", 0.74f, 0.86f, 0.52f, 0.32f, 0.38f, 0.68f, 0.44f, 0.05f },
            { "2014 Festival Bigroom Tail",  "2014", 0.86f, 0.94f, 0.55f, 0.28f, 0.40f, 0.90f, 0.50f, 0.08f },
            { "1980 LinnDrum Tight Gate",    "1980", 0.48f, 0.76f, 0.20f, 0.09f, 0.50f, 0.78f, 0.38f, 0.00f },
            { "1984 Madonna Like A Plate",   "1984", 0.70f, 0.70f, 0.40f, 0.22f, 0.44f, 0.82f, 0.40f, 0.00f },
            { "1987 Pet Shop Synths Gate",   "1987", 0.68f, 0.80f, 0.34f, 0.14f, 0.46f, 0.86f, 0.42f, 0.00f },
            { "2018 Neurofunk Metallic Slap","2018", 0.54f, 0.95f, 0.18f, 0.07f, 0.52f, 0.94f, 0.40f, 0.00f },
            { "1983 Bowie Let's Dance Room", "1983", 0.72f, 0.72f, 0.42f, 0.24f, 0.42f, 0.76f, 0.40f, 0.00f },
            { "1986 Peter Gabriel Sledge",   "1986", 0.76f, 0.84f, 0.38f, 0.16f, 0.44f, 0.74f, 0.44f, 0.04f },
            { "1994 Prodigy Breakbeat Slam", "1994", 0.60f, 0.92f, 0.24f, 0.11f, 0.48f, 0.84f, 0.42f, 0.00f },
            { "1985 Tears For Fears Gate",   "1985", 0.80f, 0.78f, 0.46f, 0.24f, 0.40f, 0.80f, 0.46f, 0.04f },
            { "2020 Phonk Cowbell Smash",    "2020", 0.52f, 0.94f, 0.22f, 0.10f, 0.50f, 0.88f, 0.38f, 0.00f },
            { "1981 Abba Super Plate OTT",   "1981", 0.66f, 0.66f, 0.44f, 0.28f, 0.42f, 0.80f, 0.38f, 0.00f },
            { "1988 Metallica Justice Dry",  "1988", 0.44f, 0.88f, 0.16f, 0.08f, 0.52f, 0.86f, 0.34f, 0.00f },
            { "2011 Skrillex Vocal Chop OTT","2011", 0.64f, 0.96f, 0.26f, 0.12f, 0.46f, 0.92f, 0.42f, 0.00f },
            { "1984 Van Halen Jump Synth",   "1984", 0.74f, 0.76f, 0.42f, 0.20f, 0.42f, 0.82f, 0.42f, 0.00f },
            { "1987 Guns Appetite Snare",    "1987", 0.72f, 0.82f, 0.36f, 0.18f, 0.44f, 0.78f, 0.42f, 0.00f },
            { "1997 Daft Homework Pump",     "1997", 0.58f, 0.90f, 0.28f, 0.14f, 0.46f, 0.72f, 0.40f, 0.00f },
            { "1982 Thriller Bass & Snare",  "1982", 0.56f, 0.74f, 0.26f, 0.14f, 0.48f, 0.80f, 0.36f, 0.00f },
            { "1989 Depeche Violator Gate",  "1989", 0.76f, 0.86f, 0.40f, 0.18f, 0.42f, 0.74f, 0.44f, 0.04f },
            { "2015 Flume Future Snare",     "2015", 0.70f, 0.94f, 0.32f, 0.14f, 0.46f, 0.90f, 0.44f, 0.00f },
            { "1985 Simple Minds Anthem",    "1985", 0.84f, 0.80f, 0.48f, 0.26f, 0.40f, 0.82f, 0.46f, 0.05f },
            { "1992 Rage Bombtrack Room",    "1992", 0.62f, 0.88f, 0.34f, 0.20f, 0.44f, 0.76f, 0.40f, 0.00f },
            { "1986 Top Gun Danger Plate",   "1986", 0.78f, 0.84f, 0.44f, 0.20f, 0.42f, 0.86f, 0.44f, 0.04f },
            { "Subtle Glue Parallel OTT",    "2024", 0.55f, 0.45f, 0.50f, 0.35f, 0.35f, 0.68f, 0.30f, 0.00f }
        }};

        for (size_t i = 0; i < items.size(); ++i)
        {
            const auto& s = items[i];
            presets.push_back(FactoryPresetBuilder::makeOtt(
                "ott_" + juce::String(static_cast<int>(i + 1)).paddedLeft('0', 2),
                s.name, s.era, s.dec, s.ott, s.hold, s.rel, s.thr, s.tone, s.mix, s.fb));
        }
    }

    void populateOrbitPresets()
    {
        struct Spec { const char* name; const char* era; float tt, tf, cd, orate, odep, ev, mix, fb; };
        constexpr std::array<Spec, 35> items {{
            { "1973 Dark Side Tape Orbit",   "1973", 0.44f, 0.58f, 0.76f, 0.28f, 0.82f, 0.58f, 0.42f, 0.10f },
            { "1974 Space Echo RE-201 Spin", "1974", 0.36f, 0.62f, 0.68f, 0.35f, 0.78f, 0.52f, 0.40f, 0.08f },
            { "1977 Heroes Berlin Hall Orbit","1977",0.48f, 0.52f, 0.84f, 0.22f, 0.74f, 0.68f, 0.44f, 0.10f },
            { "1979 The Wall Doppler Trail", "1979", 0.56f, 0.64f, 0.80f, 0.26f, 0.86f, 0.60f, 0.44f, 0.12f },
            { "1968 Echoplex EP-2 Satellite","1968", 0.28f, 0.54f, 0.58f, 0.42f, 0.72f, 0.46f, 0.38f, 0.06f },
            { "1971 Meddle Echoes Sonar",    "1971", 0.62f, 0.68f, 0.88f, 0.18f, 0.88f, 0.64f, 0.48f, 0.15f },
            { "1975 Binson Echorec Drum",    "1975", 0.32f, 0.60f, 0.64f, 0.48f, 0.76f, 0.50f, 0.40f, 0.08f },
            { "1980 Dub King Tubby Cosmos",  "1980", 0.42f, 0.76f, 0.74f, 0.32f, 0.84f, 0.54f, 0.46f, 0.18f },
            { "1984 U2 Unforgettable Orbit", "1984", 0.38f, 0.56f, 0.82f, 0.30f, 0.70f, 0.66f, 0.42f, 0.08f },
            { "1994 Biosphere Subzero Spin", "1994", 0.68f, 0.64f, 0.90f, 0.14f, 0.92f, 0.72f, 0.50f, 0.16f },
            { "1969 Abbey Road TapeADT Spin","1969", 0.18f, 0.38f, 0.54f, 0.52f, 0.68f, 0.56f, 0.36f, 0.00f },
            { "1976 Jarre Oxygene Carousel", "1976", 0.40f, 0.62f, 0.78f, 0.38f, 0.85f, 0.60f, 0.44f, 0.12f },
            { "1978 Fripp Frippertronics",   "1978", 0.78f, 0.78f, 0.86f, 0.16f, 0.80f, 0.65f, 0.48f, 0.20f },
            { "1982 Eno On Land Swamp Orbit","1982", 0.58f, 0.60f, 0.88f, 0.15f, 0.76f, 0.74f, 0.46f, 0.12f },
            { "1991 Massive Blue Lines Dub", "1991", 0.46f, 0.66f, 0.72f, 0.28f, 0.82f, 0.52f, 0.42f, 0.14f },
            { "1967 Hendrix Axis Doppler",   "1967", 0.26f, 0.50f, 0.56f, 0.62f, 0.88f, 0.44f, 0.40f, 0.06f },
            { "1972 Tangerine Phaedra Loop", "1972", 0.52f, 0.68f, 0.80f, 0.24f, 0.84f, 0.58f, 0.45f, 0.14f },
            { "1985 Kate Bush Hounds Orbit", "1985", 0.44f, 0.54f, 0.84f, 0.34f, 0.78f, 0.68f, 0.44f, 0.10f },
            { "1993 Orb Little Fluffy Cloud","1993", 0.54f, 0.64f, 0.86f, 0.22f, 0.90f, 0.64f, 0.46f, 0.14f },
            { "1970 Lee Scratch Black Ark",  "1970", 0.34f, 0.74f, 0.68f, 0.40f, 0.80f, 0.48f, 0.44f, 0.16f },
            { "1981 Cure Faith Cavern Spin", "1981", 0.48f, 0.58f, 0.82f, 0.25f, 0.74f, 0.66f, 0.42f, 0.10f },
            { "1996 Portishead Tape Ghost",  "1996", 0.38f, 0.60f, 0.74f, 0.30f, 0.76f, 0.58f, 0.40f, 0.10f },
            { "2000 Radiohead Kid A Drift",  "2000", 0.60f, 0.66f, 0.88f, 0.20f, 0.86f, 0.70f, 0.46f, 0.14f },
            { "1974 Kraftwerk Autobahn Pan", "1974", 0.30f, 0.52f, 0.66f, 0.46f, 0.84f, 0.54f, 0.38f, 0.06f },
            { "1983 Police Synchronicity",   "1983", 0.36f, 0.54f, 0.74f, 0.36f, 0.72f, 0.60f, 0.40f, 0.08f },
            { "1998 Boards Music Has Orbit", "1998", 0.50f, 0.62f, 0.80f, 0.24f, 0.82f, 0.62f, 0.44f, 0.12f },
            { "1966 Watkins Copicat Whirl",  "1966", 0.22f, 0.48f, 0.52f, 0.56f, 0.74f, 0.45f, 0.36f, 0.05f },
            { "1979 Joy Division Unknown",   "1979", 0.42f, 0.56f, 0.78f, 0.28f, 0.70f, 0.64f, 0.40f, 0.08f },
            { "1988 My Bloody Loveless Spin","1988", 0.46f, 0.68f, 0.86f, 0.32f, 0.88f, 0.68f, 0.48f, 0.16f },
            { "2008 Tame Lonerism Phaser",   "2008", 0.34f, 0.58f, 0.72f, 0.44f, 0.86f, 0.56f, 0.42f, 0.10f },
            { "1975 Queen Prophet Tape",     "1975", 0.28f, 0.50f, 0.68f, 0.40f, 0.76f, 0.58f, 0.38f, 0.06f },
            { "1986 Talk Talk Colour Spring","1986", 0.52f, 0.56f, 0.84f, 0.20f, 0.72f, 0.70f, 0.42f, 0.10f },
            { "1995 Aphex Selected Orbit",   "1995", 0.64f, 0.66f, 0.90f, 0.18f, 0.92f, 0.72f, 0.48f, 0.15f },
            { "2019 Dune Arrakis Sandstorm", "2019", 0.72f, 0.70f, 0.92f, 0.14f, 0.94f, 0.76f, 0.52f, 0.18f },
            { "Gentle Stereo Slap Orbit",    "2024", 0.16f, 0.32f, 0.48f, 0.32f, 0.52f, 0.55f, 0.30f, 0.00f }
        }};

        for (size_t i = 0; i < items.size(); ++i)
        {
            const auto& s = items[i];
            presets.push_back(FactoryPresetBuilder::makeOrbit(
                "orbit_" + juce::String(static_cast<int>(i + 1)).paddedLeft('0', 2),
                s.name, s.era, s.tt, s.tf, s.cd, s.orate, s.odep, s.ev, s.mix, s.fb));
        }
    }

    void populateStepPresets()
    {
        static constexpr std::array<float, 16> tranceGates { 1.0f, 0.15f, 0.95f, 0.15f, 1.0f, 0.20f, 0.95f, 0.15f, 1.0f, 0.15f, 0.95f, 0.25f, 1.0f, 0.40f, 0.95f, 0.30f };
        static constexpr std::array<float, 16> octaveArp   { 0.0f, 12.0f, 0.0f, 12.0f, 7.0f, 19.0f, 7.0f, 19.0f, 5.0f, 17.0f, 5.0f, 17.0f, 12.0f, 24.0f, 19.0f, 12.0f };
        static constexpr std::array<float, 16> fifthStair  { 0.0f, 0.0f, 7.0f, 7.0f, 12.0f, 12.0f, 19.0f, 19.0f, 24.0f, 19.0f, 12.0f, 7.0f, 5.0f, 7.0f, 12.0f, 0.0f };
        static constexpr std::array<float, 16> subDropSeq  { 0.0f, 0.0f, -12.0f, -12.0f, 0.0f, 7.0f, -12.0f, -24.0f, 0.0f, 0.0f, 12.0f, 0.0f, -7.0f, -12.0f, -19.0f, -24.0f };
        static constexpr std::array<float, 16> pulseGates  { 1.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0.5f, 1.0f, 0.5f };
        static constexpr std::array<float, 16> polyGates   { 1.0f, 0.3f, 0.3f, 1.0f, 0.3f, 0.3f, 1.0f, 0.3f, 1.0f, 0.3f, 0.3f, 1.0f, 0.3f, 1.0f, 0.3f, 0.8f };

        struct Spec {
            const char* name; const char* era;
            float sz, frz, rate, chop, pseq, tone;
            const std::array<float, 16>* g;
            const std::array<float, 16>* s;
            float mix, fb;
        };

        constexpr std::array<Spec, 35> items {{
            { "1971 Won't Get Fooled Gate",  "1971", 0.55f, 0.45f, 0.68f, 0.88f, 0.25f, 0.72f, &tranceGates, &octaveArp,  0.44f, 0.00f },
            { "1977 I Feel Love Arp Tail",   "1977", 0.62f, 0.65f, 0.72f, 0.82f, 0.85f, 0.82f, &tranceGates, &octaveArp,  0.46f, 0.06f },
            { "1999 Sandstorm Freeze Arp",   "1999", 0.70f, 0.82f, 0.75f, 0.90f, 0.95f, 0.88f, &pulseGates,  &fifthStair, 0.48f, 0.08f },
            { "2004 Cross Justice Chop",     "2004", 0.58f, 0.55f, 0.68f, 0.92f, 0.70f, 0.84f, &polyGates,   &subDropSeq, 0.44f, 0.04f },
            { "1983 Blue Monday 16th Verb",  "1983", 0.52f, 0.40f, 0.70f, 0.85f, 0.50f, 0.76f, &pulseGates,  &octaveArp,  0.42f, 0.00f },
            { "1991 Massive Unfinished Chop","1991", 0.64f, 0.60f, 0.50f, 0.75f, 0.45f, 0.66f, &polyGates,   &subDropSeq, 0.42f, 0.05f },
            { "1997 Chemical Block Rockin",  "1997", 0.60f, 0.70f, 0.68f, 0.88f, 0.80f, 0.80f, &tranceGates, &subDropSeq, 0.45f, 0.06f },
            { "2001 Discovery Filter Arp",   "2001", 0.66f, 0.76f, 0.72f, 0.84f, 0.90f, 0.86f, &tranceGates, &fifthStair, 0.46f, 0.08f },
            { "1979 Gary Cars Stutter Hall", "1979", 0.58f, 0.50f, 0.66f, 0.80f, 0.60f, 0.74f, &pulseGates,  &octaveArp,  0.40f, 0.00f },
            { "1994 Orbital Chime Sequence", "1994", 0.74f, 0.80f, 0.68f, 0.78f, 0.92f, 0.84f, &polyGates,   &fifthStair, 0.48f, 0.10f },
            { "2007 Deadmau5 Strobe Pluck",  "2007", 0.78f, 0.85f, 0.70f, 0.76f, 0.88f, 0.88f, &tranceGates, &octaveArp,  0.48f, 0.10f },
            { "1985 Kate Running Gate",      "1985", 0.62f, 0.52f, 0.52f, 0.74f, 0.40f, 0.70f, &polyGates,   &fifthStair, 0.42f, 0.04f },
            { "1992 Underworld Rez Chop",    "1992", 0.68f, 0.74f, 0.72f, 0.86f, 0.78f, 0.82f, &tranceGates, &octaveArp,  0.45f, 0.06f },
            { "2010 Prydz Opus Rising Arp",  "2010", 0.80f, 0.88f, 0.74f, 0.80f, 0.96f, 0.90f, &pulseGates,  &fifthStair, 0.50f, 0.12f },
            { "1975 Moroder Munich Pulse",   "1975", 0.54f, 0.48f, 0.68f, 0.84f, 0.72f, 0.78f, &pulseGates,  &octaveArp,  0.42f, 0.00f },
            { "1996 Prodigy Firestarter",    "1996", 0.50f, 0.62f, 0.84f, 0.94f, 0.65f, 0.86f, &tranceGates, &subDropSeq, 0.44f, 0.04f },
            { "2003 Fischerspooner Emerge",  "2003", 0.60f, 0.68f, 0.68f, 0.88f, 0.82f, 0.84f, &pulseGates,  &octaveArp,  0.44f, 0.04f },
            { "1988 Bomb The Bass Beat Dis", "1988", 0.52f, 0.54f, 0.66f, 0.86f, 0.55f, 0.76f, &polyGates,   &subDropSeq, 0.40f, 0.00f },
            { "1998 Fatboy Praise Chop",     "1998", 0.64f, 0.72f, 0.68f, 0.82f, 0.76f, 0.80f, &tranceGates, &fifthStair, 0.44f, 0.05f },
            { "2013 Disclosure Latch Gate",  "2013", 0.58f, 0.60f, 0.54f, 0.78f, 0.68f, 0.82f, &polyGates,   &octaveArp,  0.42f, 0.04f },
            { "1981 Yazoo Situation Seq",    "1981", 0.56f, 0.46f, 0.68f, 0.82f, 0.64f, 0.78f, &pulseGates,  &octaveArp,  0.40f, 0.00f },
            { "1995 Leftfield Phat Planet",  "1995", 0.72f, 0.78f, 0.52f, 0.84f, 0.86f, 0.72f, &polyGates,   &subDropSeq, 0.46f, 0.08f },
            { "2006 Trentemoller Moan Chop", "2006", 0.70f, 0.74f, 0.50f, 0.80f, 0.74f, 0.70f, &tranceGates, &subDropSeq, 0.44f, 0.06f },
            { "1978 Yellow Magic Rydeen",    "1978", 0.54f, 0.50f, 0.70f, 0.84f, 0.80f, 0.84f, &pulseGates,  &fifthStair, 0.42f, 0.00f },
            { "1993 Aphex Polygon Window",   "1993", 0.66f, 0.82f, 0.86f, 0.92f, 0.94f, 0.88f, &polyGates,   &octaveArp,  0.46f, 0.08f },
            { "2017 Bicep Glue Break Arp",   "2017", 0.76f, 0.84f, 0.68f, 0.76f, 0.84f, 0.80f, &tranceGates, &fifthStair, 0.48f, 0.10f },
            { "1984 Bronski Smalltown Seq",  "1984", 0.62f, 0.56f, 0.68f, 0.80f, 0.72f, 0.80f, &pulseGates,  &octaveArp,  0.42f, 0.00f },
            { "1990 808 State Pacific Arp",  "1990", 0.68f, 0.70f, 0.68f, 0.78f, 0.82f, 0.82f, &polyGates,   &fifthStair, 0.44f, 0.06f },
            { "2009 Fever Ray Triangle Gate","2009", 0.74f, 0.80f, 0.48f, 0.82f, 0.78f, 0.72f, &tranceGates, &subDropSeq, 0.46f, 0.08f },
            { "1986 Art Of Noise Paranoimia","1986", 0.52f, 0.64f, 0.85f, 0.95f, 0.88f, 0.86f, &pulseGates,  &octaveArp,  0.42f, 0.00f },
            { "1999 Cassius 1999 Filter",    "1999", 0.60f, 0.66f, 0.68f, 0.84f, 0.76f, 0.82f, &tranceGates, &octaveArp,  0.42f, 0.04f },
            { "2015 Jamie XX Loud Places",   "2015", 0.74f, 0.78f, 0.52f, 0.72f, 0.80f, 0.84f, &polyGates,   &fifthStair, 0.46f, 0.08f },
            { "1989 Nitzer Ebb Control",     "1989", 0.48f, 0.52f, 0.68f, 0.90f, 0.60f, 0.80f, &pulseGates,  &subDropSeq, 0.40f, 0.00f },
            { "2022 Fred Again Delilah Chop","2022", 0.72f, 0.82f, 0.68f, 0.78f, 0.86f, 0.86f, &tranceGates, &fifthStair, 0.48f, 0.08f },
            { "Subtle 1/8th Pulse Chamber",  "2024", 0.48f, 0.35f, 0.32f, 0.48f, 0.35f, 0.70f, &pulseGates,  &octaveArp,  0.32f, 0.00f }
        }};

        for (size_t i = 0; i < items.size(); ++i)
        {
            const auto& s = items[i];
            presets.push_back(FactoryPresetBuilder::makeStep(
                "step_" + juce::String(static_cast<int>(i + 1)).paddedLeft('0', 2),
                s.name, s.era, s.sz, s.frz, s.rate, s.chop, s.pseq, s.tone,
                *s.g, *s.s, s.mix, s.fb));
        }
    }

    void populateShowcaseRig()
    {
        FactoryPresetEntry rig;
        rig.id            = "rig_interstellar_orbiting_choir";
        rig.name          = "Interstellar Orbiting Choir";
        rig.category      = "Signature Rigs";
        rig.eraTag        = "2014";
        rig.primaryEngine = ReverbNodeType::ChoirVerb;
        rig.dryWetMix     = 0.52f;
        rig.globalFeedback= 0.16f;

        NodeSnapshot choir;
        choir.id   = 1;
        choir.type = ReverbNodeType::ChoirVerb;
        choir.name = "Choir-Verb";
        choir.uiX  = 240.0f;
        choir.uiY  = 175.0f;
        choir.normalizedParams[ChoirVerbNode::Decay]      = 0.84f;
        choir.normalizedParams[ChoirVerbNode::Shimmer]    = 0.76f;
        choir.normalizedParams[ChoirVerbNode::Vowel]      = 0.48f;
        choir.normalizedParams[ChoirVerbNode::VowelSweep] = 0.72f;
        choir.normalizedParams[ChoirVerbNode::FormantMix] = 0.80f;
        choir.normalizedParams[ChoirVerbNode::Damping]    = 0.28f;

        NodeSnapshot orbit;
        orbit.id   = 2;
        orbit.type = ReverbNodeType::OrbitVerb;
        orbit.name = "Orbit-Verb";
        orbit.uiX  = 460.0f;
        orbit.uiY  = 175.0f;
        orbit.normalizedParams[OrbitVerbNode::TapeTime]       = 0.46f;
        orbit.normalizedParams[OrbitVerbNode::TapeFeedback]   = 0.58f;
        orbit.normalizedParams[OrbitVerbNode::CathedralDecay] = 0.86f;
        orbit.normalizedParams[OrbitVerbNode::OrbitRate]      = 0.24f;
        orbit.normalizedParams[OrbitVerbNode::OrbitDepth]     = 0.88f;
        orbit.normalizedParams[OrbitVerbNode::EchoVerbMix]    = 0.66f;

        rig.graph.nodes.push_back(std::move(choir));
        rig.graph.nodes.push_back(std::move(orbit));
        rig.graph.cables.push_back({ 0, 1 });
        rig.graph.cables.push_back({ 1, 2 });
        rig.graph.cables.push_back({ 2, -1 });

        presets.push_back(std::move(rig));
    }

    std::vector<FactoryPresetEntry> presets;
};

} // namespace Everyverb
