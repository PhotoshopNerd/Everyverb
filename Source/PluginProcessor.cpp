#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <algorithm>
#include <cmath>

EveryverbAudioProcessor::EveryverbAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)
                         .withInput("Sidechain", juce::AudioChannelSet::stereo(), false)),
      apvts(*this, &undoManager, "PARAMETERS", Everyverb::EveryverbState::createParameterLayout())
{
    for (auto& nodeArr : rtBaseNodeParams)
        for (auto& p : nodeArr)
            p.store(0.5f, std::memory_order_relaxed);

    presetManager.onGraphLoaded = [this](const Everyverb::GraphSnapshot& newGraph, const juce::String&)
    {
        applySnapshotToDSP(newGraph);
    };

    midiController.onNodeParamFromMidi = [this](int uiNodeId, int paramId, float normVal)
    {
        setNodeParameter(uiNodeId, paramId, normVal);
        if (auto* editor = dynamic_cast<EveryverbEditor*>(getActiveEditor()))
            editor->syncSelectedNodeInspector();
    };

    midiController.onProgramChangePreset = [this](int presetIndex)
    {
        const auto& allFactory = Everyverb::FactoryPresetBank::getInstance().getAllPresets();
        if (presetIndex >= 0 && presetIndex < static_cast<int>(allFactory.size()))
        {
            presetManager.loadFactoryPresetById(allFactory[static_cast<size_t>(presetIndex)].id);
        }
        else
        {
            const int userIdx = presetIndex - static_cast<int>(allFactory.size());
            const auto userNames = presetManager.getUserPresetNames();
            if (userIdx >= 0 && userIdx < userNames.size())
                presetManager.loadUserPreset(userNames[userIdx]);
        }
    };

    // Load default factory preset on startup
    presetManager.loadFactoryPresetById("choir_01");
}

EveryverbAudioProcessor::~EveryverbAudioProcessor() = default;

void EveryverbAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    reverbGraph.prepare(sampleRate, samplesPerBlock);
    modMatrix.prepare(sampleRate);
    wetScratchBuffer.setSize(2, std::max(64, samplesPerBlock), false, true, false);
    applySnapshotToDSP(currentSnapshot);
}

void EveryverbAudioProcessor::releaseResources()
{
    reverbGraph.reset();
}

bool EveryverbAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto mainOut = layouts.getMainOutputChannelSet();
    if (mainOut != juce::AudioChannelSet::mono() && mainOut != juce::AudioChannelSet::stereo())
        return false;

    if (layouts.getMainInputChannelSet() != mainOut)
        return false;

    return true;
}

int EveryverbAudioProcessor::toGraphId(int uiNodeId) const noexcept
{
    if (uiNodeId == Everyverb::DynamicReverbGraph::GraphInputId
        || uiNodeId == Everyverb::DynamicReverbGraph::GraphOutputId)
        return uiNodeId;

    auto it = uiToDspId.find(uiNodeId);
    return (it != uiToDspId.end()) ? it->second : -1;
}

float EveryverbAudioProcessor::getNodeOutputLevel(int uiNodeId) const noexcept
{
    return reverbGraph.getNodeOutputLevel(toGraphId(uiNodeId));
}

void EveryverbAudioProcessor::applySnapshotToDSP(const Everyverb::GraphSnapshot& snap)
{
    currentSnapshot = snap;
    uiToDspId.clear();
    reverbGraph.clearGraph();

    for (const auto& node : currentSnapshot.nodes)
    {
        const int dspId = reverbGraph.addNode(node.type);
        if (dspId > 0)
        {
            uiToDspId[node.id] = dspId;
            for (const auto& [pid, val] : node.normalizedParams)
            {
                reverbGraph.setNodeParameter(dspId, pid, val);
                if (dspId < MaxRtNodes && pid >= 0 && pid < MaxRtParams)
                    rtBaseNodeParams[static_cast<size_t>(dspId)][static_cast<size_t>(pid)]
                        .store(val, std::memory_order_relaxed);
            }

            if (node.hasStepPattern)
            {
                for (int s = 0; s < Everyverb::StepVerbNode::NumSteps; ++s)
                {
                    reverbGraph.setStepVerbGate(dspId, s, node.stepGates[static_cast<size_t>(s)]);
                    reverbGraph.setStepVerbSemitones(dspId, s, node.stepSemitones[static_cast<size_t>(s)]);
                }
            }
        }
    }

    for (const auto& cable : currentSnapshot.cables)
    {
        const int fromDsp = toGraphId(cable.fromNodeId);
        const int toDsp   = toGraphId(cable.toNodeId);
        if (fromDsp != -1 && toDsp != -999)
            reverbGraph.connect(fromDsp, toDsp);
    }

    activeModRoutes = currentSnapshot.modRoutes;
    syncModRoutesToAudioThread();
}

int EveryverbAudioProcessor::addModularNode(Everyverb::ReverbNodeType type,
                                            const juce::String& name,
                                            float uiX,
                                            float uiY)
{
    int nextUiId = 1;
    for (const auto& n : currentSnapshot.nodes)
        nextUiId = std::max(nextUiId, n.id + 1);

    Everyverb::NodeSnapshot snap;
    snap.id   = nextUiId;
    snap.type = type;
    snap.name = name;
    snap.uiX  = uiX;
    snap.uiY  = uiY;

    const auto descs = getNodeDescriptors(nextUiId);
    for (const auto& d : descs)
        snap.normalizedParams[d.paramId] = d.normalizedValue;

    if (type == Everyverb::ReverbNodeType::StepVerb)
    {
        snap.hasStepPattern = true;
        Everyverb::StepVerbNode tmp;
        for (int s = 0; s < Everyverb::StepVerbNode::NumSteps; ++s)
        {
            snap.stepGates[static_cast<size_t>(s)]     = tmp.getStepGate(s);
            snap.stepSemitones[static_cast<size_t>(s)] = tmp.getStepSemitones(s);
        }
    }

    currentSnapshot.nodes.push_back(std::move(snap));
    applySnapshotToDSP(currentSnapshot);
    return nextUiId;
}

void EveryverbAudioProcessor::removeModularNode(int uiNodeId)
{
    midiController.removeMappingsForDeletedNode(uiNodeId);

    currentSnapshot.nodes.erase(
        std::remove_if(currentSnapshot.nodes.begin(), currentSnapshot.nodes.end(),
                       [uiNodeId](const Everyverb::NodeSnapshot& n) { return n.id == uiNodeId; }),
        currentSnapshot.nodes.end());

    currentSnapshot.cables.erase(
        std::remove_if(currentSnapshot.cables.begin(), currentSnapshot.cables.end(),
                       [uiNodeId](const Everyverb::CableSnapshot& c)
                       {
                           return c.fromNodeId == uiNodeId || c.toNodeId == uiNodeId;
                       }),
        currentSnapshot.cables.end());

    currentSnapshot.modRoutes.erase(
        std::remove_if(currentSnapshot.modRoutes.begin(), currentSnapshot.modRoutes.end(),
                       [uiNodeId](const Everyverb::NodeModRoute& r) { return r.targetNodeId == uiNodeId; }),
        currentSnapshot.modRoutes.end());

    applySnapshotToDSP(currentSnapshot);
}

void EveryverbAudioProcessor::moveModularNode(int uiNodeId, float uiX, float uiY)
{
    for (auto& n : currentSnapshot.nodes)
    {
        if (n.id == uiNodeId)
        {
            n.uiX = uiX;
            n.uiY = uiY;
            break;
        }
    }
}

bool EveryverbAudioProcessor::connectModularNodes(int fromUiId, int toUiId)
{
    const int fromDsp = toGraphId(fromUiId);
    const int toDsp   = toGraphId(toUiId);
    if (!reverbGraph.connect(fromDsp, toDsp))
        return false;

    // When chaining two reverb nodes in series, auto-detach redundant parallel cables
    if (fromUiId > 0 && toUiId > 0)
    {
        disconnectModularNodes(fromUiId, Everyverb::DynamicReverbGraph::GraphOutputId);
        disconnectModularNodes(Everyverb::DynamicReverbGraph::GraphInputId, toUiId);
    }

    const Everyverb::CableSnapshot c { fromUiId, toUiId };
    if (std::find_if(currentSnapshot.cables.begin(), currentSnapshot.cables.end(),
                     [&c](const Everyverb::CableSnapshot& x)
                     {
                         return x.fromNodeId == c.fromNodeId && x.toNodeId == c.toNodeId;
                     }) == currentSnapshot.cables.end())
    {
        currentSnapshot.cables.push_back(c);
    }
    return true;
}

void EveryverbAudioProcessor::disconnectModularNodes(int fromUiId, int toUiId)
{
    reverbGraph.disconnect(toGraphId(fromUiId), toGraphId(toUiId));
    currentSnapshot.cables.erase(
        std::remove_if(currentSnapshot.cables.begin(), currentSnapshot.cables.end(),
                       [fromUiId, toUiId](const Everyverb::CableSnapshot& c)
                       {
                           return c.fromNodeId == fromUiId && c.toNodeId == toUiId;
                       }),
        currentSnapshot.cables.end());
}

void EveryverbAudioProcessor::setNodeParameter(int uiNodeId, int paramId, float normalizedValue)
{
    const float v = std::clamp(normalizedValue, 0.0f, 1.0f);
    for (auto& n : currentSnapshot.nodes)
    {
        if (n.id == uiNodeId)
        {
            n.normalizedParams[paramId] = v;
            break;
        }
    }

    const int dspId = toGraphId(uiNodeId);
    reverbGraph.setNodeParameter(dspId, paramId, v);
    if (dspId >= 1 && dspId < MaxRtNodes && paramId >= 0 && paramId < MaxRtParams)
        rtBaseNodeParams[static_cast<size_t>(dspId)][static_cast<size_t>(paramId)]
            .store(v, std::memory_order_relaxed);
}

void EveryverbAudioProcessor::setNodeModRoute(const Everyverb::NodeModRoute& route)
{
    bool replaced = false;
    for (auto& r : activeModRoutes)
    {
        if (r.slotIndex == route.slotIndex)
        {
            r = route;
            replaced = true;
            break;
        }
    }
    if (!replaced)
        activeModRoutes.push_back(route);

    currentSnapshot.modRoutes = activeModRoutes;
    syncModRoutesToAudioThread();
}

void EveryverbAudioProcessor::syncModRoutesToAudioThread()
{
    for (int i = 0; i < MaxRtRoutes; ++i)
        rtModRoutes[static_cast<size_t>(i)].enabled.store(false, std::memory_order_relaxed);

    for (const auto& r : activeModRoutes)
    {
        const int idx = r.slotIndex - 1;
        if (idx < 0 || idx >= MaxRtRoutes)
            continue;

        auto& rt = rtModRoutes[static_cast<size_t>(idx)];
        rt.source.store(static_cast<int>(r.source), std::memory_order_relaxed);
        rt.targetDspId.store(toGraphId(r.targetNodeId), std::memory_order_relaxed);
        rt.targetParamId.store(r.targetParamId, std::memory_order_relaxed);
        rt.depth.store(r.depth, std::memory_order_relaxed);
        rt.enabled.store(r.enabled, std::memory_order_release);
    }
}

void EveryverbAudioProcessor::setStepVerbGate(int uiNodeId, int stepIdx, float gate)
{
    for (auto& n : currentSnapshot.nodes)
        if (n.id == uiNodeId && stepIdx >= 0 && stepIdx < Everyverb::StepVerbNode::NumSteps)
            n.stepGates[static_cast<size_t>(stepIdx)] = gate;

    reverbGraph.setStepVerbGate(toGraphId(uiNodeId), stepIdx, gate);
}

void EveryverbAudioProcessor::setStepVerbSemitones(int uiNodeId, int stepIdx, float semitones)
{
    for (auto& n : currentSnapshot.nodes)
        if (n.id == uiNodeId && stepIdx >= 0 && stepIdx < Everyverb::StepVerbNode::NumSteps)
            n.stepSemitones[static_cast<size_t>(stepIdx)] = semitones;

    reverbGraph.setStepVerbSemitones(toGraphId(uiNodeId), stepIdx, semitones);
}

int EveryverbAudioProcessor::getStepVerbActiveStep(int uiNodeId) const noexcept
{
    return reverbGraph.getStepVerbActiveStep(toGraphId(uiNodeId));
}

bool EveryverbAudioProcessor::getStepVerbPattern(
    int uiNodeId,
    std::array<float, Everyverb::StepVerbNode::NumSteps>& outGates,
    std::array<float, Everyverb::StepVerbNode::NumSteps>& outSemitones) const noexcept
{
    return reverbGraph.getStepVerbPattern(toGraphId(uiNodeId), outGates, outSemitones);
}

std::vector<Everyverb::NodeInspectorPanel::ParamDescriptor>
EveryverbAudioProcessor::getNodeDescriptors(int uiNodeId) const
{
    Everyverb::ReverbNodeType type = Everyverb::ReverbNodeType::Hall;
    const Everyverb::NodeSnapshot* found = nullptr;

    for (const auto& n : currentSnapshot.nodes)
    {
        if (n.id == uiNodeId)
        {
            type  = n.type;
            found = &n;
            break;
        }
    }

    auto valOr = [found](int pid, float fallback) -> float
    {
        if (found != nullptr)
        {
            auto it = found->normalizedParams.find(pid);
            if (it != found->normalizedParams.end())
                return it->second;
        }
        return fallback;
    };

    auto pctFmt = [](float v) { return juce::String(juce::roundToInt(v * 100.0f)) + "%"; };

    switch (type)
    {
        case Everyverb::ReverbNodeType::ChoirVerb:
            return {
                { 0, "Decay",       valOr(0, 0.45f), [](float v) { return juce::String(0.4f + v * 11.6f, 2) + " s"; } },
                { 1, "Shimmer",     valOr(1, 0.55f), pctFmt },
                { 2, "Vowel",       valOr(2, 0.50f), [](float v) {
                    const char* names[] = { "U (Oo)", "O (Oh)", "A (Ah)", "E (Eh)", "I (Ee)" };
                    return juce::String(names[std::clamp(juce::roundToInt(v * 4.0f), 0, 4)]);
                } },
                { 3, "Vowel Sweep", valOr(3, 0.65f), pctFmt },
                { 4, "Formant Mix", valOr(4, 0.72f), pctFmt },
                { 5, "Damping",     valOr(5, 0.35f), pctFmt }
            };

        case Everyverb::ReverbNodeType::OttVerb:
            return {
                { 0, "Decay",        valOr(0, 0.72f), [](float v) { return juce::String(0.3f + v * 7.7f, 2) + " s"; } },
                { 1, "OTT Depth",    valOr(1, 0.75f), pctFmt },
                { 2, "Gate Hold",    valOr(2, 0.35f), [](float v) { return juce::String(juce::roundToInt(10.0f + v * 490.0f)) + " ms"; } },
                { 3, "Gate Release", valOr(3, 0.20f), [](float v) { return juce::String(juce::roundToInt(5.0f + v * 395.0f)) + " ms"; } },
                { 4, "Gate Thresh",  valOr(4, 0.45f), [](float v) { return juce::String(-48.0f + v * 48.0f, 1) + " dB"; } },
                { 5, "Tone",         valOr(5, 0.78f), pctFmt }
            };

        case Everyverb::ReverbNodeType::OrbitVerb:
            return {
                { 0, "Tape Time",   valOr(0, 0.35f), [](float v) { return juce::String(juce::roundToInt(60.0f + v * 790.0f)) + " ms"; } },
                { 1, "Tape Fb",     valOr(1, 0.45f), pctFmt },
                { 2, "Cathedral",   valOr(2, 0.55f), [](float v) { return juce::String(0.5f + v * 13.5f, 2) + " s"; } },
                { 3, "Orbit Rate",  valOr(3, 0.30f), [](float v) { return juce::String(0.05f + v * v * 3.95f, 2) + " Hz"; } },
                { 4, "Orbit Depth", valOr(4, 0.72f), pctFmt },
                { 5, "Echo/Verb",   valOr(5, 0.60f), pctFmt }
            };

        case Everyverb::ReverbNodeType::StepVerb:
            return {
                { 0, "Chamber",    valOr(0, 0.45f), pctFmt },
                { 1, "Freeze",     valOr(1, 0.50f), pctFmt },
                { 2, "Step Rate",  valOr(2, 0.65f), [](float v) {
                    if (v < 0.20f) return juce::String("1/4");
                    if (v < 0.40f) return juce::String("1/8");
                    if (v < 0.60f) return juce::String("1/8T");
                    if (v < 0.80f) return juce::String("1/16");
                    return juce::String("1/32");
                } },
                { 3, "Gate Chop",  valOr(3, 0.68f), pctFmt },
                { 4, "Pitch Seq",  valOr(4, 0.60f), pctFmt },
                { 5, "Bright",     valOr(5, 0.72f), pctFmt }
            };

        default:
            return {
                { 0, "Size",      valOr(0, 0.50f), pctFmt },
                { 1, "Decay",     valOr(1, 0.50f), pctFmt },
                { 2, "Damping",   valOr(2, 0.40f), pctFmt },
                { 3, "Pre-Delay", valOr(3, 0.15f), [](float v) { return juce::String(juce::roundToInt(v * 180.0f)) + " ms"; } }
            };
    }
}

void EveryverbAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer,
                                           juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;

    // 0. Process MIDI CCs, MIDI Learn, Pitch Bend, Mod Wheel, Aftertouch & Program Change
    midiController.processMidiBuffer(midiMessages, [this](int uiNodeId, int paramId, float normVal) noexcept
    {
        const int dspId = toGraphId(uiNodeId);
        reverbGraph.setNodeParameter(dspId, paramId, normVal);
        if (dspId >= 1 && dspId < MaxRtNodes && paramId >= 0 && paramId < MaxRtParams)
            rtBaseNodeParams[static_cast<size_t>(dspId)][static_cast<size_t>(paramId)]
                .store(normVal, std::memory_order_relaxed);
    });

    const int numSamples  = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();
    if (numSamples <= 0 || numChannels <= 0)
        return;

    // 1. Sync Host BPM
    if (auto* ph = getPlayHead())
        if (const auto pos = ph->getPosition())
            if (const auto bpm = pos->getBpm())
                reverbGraph.setHostBpm(*bpm);

    // 2. Read Global APVTS Parameters
    const float mixTarget      = apvts.getRawParameterValue(Everyverb::ParamIDs::dryWetMix)->load();
    const float fbTarget       = apvts.getRawParameterValue(Everyverb::ParamIDs::globalFeedback)->load();
    const float outGainDb      = apvts.getRawParameterValue(Everyverb::ParamIDs::outputGainDb)->load();
    const float outGainTarget  = std::pow(10.0f, outGainDb * 0.05f);

    const float lfo1Rate  = apvts.getRawParameterValue(Everyverb::ParamIDs::lfo1Rate)->load();
    const int   lfo1Shape = static_cast<int>(apvts.getRawParameterValue(Everyverb::ParamIDs::lfo1Shape)->load());
    const float lfo2Rate  = apvts.getRawParameterValue(Everyverb::ParamIDs::lfo2Rate)->load();
    const int   lfo2Shape = static_cast<int>(apvts.getRawParameterValue(Everyverb::ParamIDs::lfo2Shape)->load());

    const float duckThresh = apvts.getRawParameterValue(Everyverb::ParamIDs::duckThresholdDb)->load();
    const float duckAtk    = apvts.getRawParameterValue(Everyverb::ParamIDs::duckAttackMs)->load();
    const float duckRel    = apvts.getRawParameterValue(Everyverb::ParamIDs::duckReleaseMs)->load();
    const float duckAmt    = apvts.getRawParameterValue(Everyverb::ParamIDs::duckAmount)->load();

    reverbGraph.setGlobalFeedback(fbTarget);

    // 3. Advance LFOs & Envelope Followers
    modMatrix.getLFO1().setParameters(lfo1Rate, static_cast<Everyverb::LfoShape>(lfo1Shape));
    modMatrix.getLFO2().setParameters(lfo2Rate, static_cast<Everyverb::LfoShape>(lfo2Shape));
    modMatrix.getDryEnvFollower().setThresholdDb(duckThresh);
    modMatrix.getDryEnvFollower().setTimesMs(duckAtk, duckRel);
    modMatrix.getSidechainFollower().setThresholdDb(duckThresh);
    modMatrix.getSidechainFollower().setTimesMs(duckAtk, duckRel);

    modMatrix.setSlot(0, Everyverb::ModSource::EnvFollowerDry,
                      Everyverb::ModDest::WetGainDucking, -duckAmt, duckAmt > 0.001f);

    const juce::AudioBuffer<float>* scBus = nullptr;
    if (getBusCount(true) > 1 && getBus(true, 1)->isEnabled())
    {
        const auto scView = getBusBuffer(buffer, true, 1);
        if (scView.getNumChannels() > 0)
            scBus = &scView;
    }

    auto mainBus = getBusBuffer(buffer, true, 0);
    modMatrix.processBlock(mainBus, scBus, numSamples);

    // 4. Evaluate User Modulation Routes (LFOs, Envelopes, MIDI Performance, Macros 1-8)
    for (int i = 0; i < MaxRtRoutes; ++i)
    {
        const auto& rt = rtModRoutes[static_cast<size_t>(i)];
        if (!rt.enabled.load(std::memory_order_acquire))
            continue;

        const int dspId   = rt.targetDspId.load(std::memory_order_relaxed);
        const int paramId = rt.targetParamId.load(std::memory_order_relaxed);
        const float depth = rt.depth.load(std::memory_order_relaxed);

        if (dspId < 1 || dspId >= MaxRtNodes || paramId < 0 || paramId >= MaxRtParams)
            continue;

        float modVal = 0.0f;
        const auto src = static_cast<Everyverb::ModSource>(rt.source.load(std::memory_order_relaxed));
        switch (src)
        {
            case Everyverb::ModSource::LFO1:                 modVal = modMatrix.getLFO1().getCurrentValue(); break;
            case Everyverb::ModSource::LFO2:                 modVal = modMatrix.getLFO2().getCurrentValue(); break;
            case Everyverb::ModSource::EnvFollowerDry:       modVal = modMatrix.getDryEnvFollower().getCurrentValue(); break;
            case Everyverb::ModSource::EnvFollowerSidechain: modVal = modMatrix.getSidechainFollower().getCurrentValue(); break;
            case Everyverb::ModSource::MidiModWheel:         modVal = midiController.getModWheel(); break;
            case Everyverb::ModSource::MidiPitchBend:        modVal = midiController.getPitchBend(); break;
            case Everyverb::ModSource::MidiAftertouch:       modVal = midiController.getAftertouch(); break;
            case Everyverb::ModSource::MidiVelocity:         modVal = midiController.getLastVelocity(); break;
            case Everyverb::ModSource::Macro1:
            case Everyverb::ModSource::Macro2:
            case Everyverb::ModSource::Macro3:
            case Everyverb::ModSource::Macro4:
            case Everyverb::ModSource::Macro5:
            case Everyverb::ModSource::Macro6:
            case Everyverb::ModSource::Macro7:
            case Everyverb::ModSource::Macro8:
            {
                const int macroIdx = static_cast<int>(src) - static_cast<int>(Everyverb::ModSource::Macro1);
                modVal = apvts.getRawParameterValue(
                    Everyverb::ParamIDs::allMacros[static_cast<size_t>(macroIdx)])->load();
                break;
            }
            default: break;
        }

        const float base = rtBaseNodeParams[static_cast<size_t>(dspId)][static_cast<size_t>(paramId)]
                               .load(std::memory_order_relaxed);
        reverbGraph.setNodeParameter(dspId, paramId, std::clamp(base + modVal * depth, 0.0f, 1.0f));
    }

    // 5. Render Modular Reverb DAG & Equal-Power Dry/Wet Mix
    if (wetScratchBuffer.getNumSamples() < numSamples)
        wetScratchBuffer.setSize(2, numSamples, false, true, true);

    reverbGraph.process(mainBus, wetScratchBuffer, numSamples);
    modMatrix.applyWetDucking(wetScratchBuffer, numSamples);

    const int outCh = mainBus.getNumChannels();
    for (int n = 0; n < numSamples; ++n)
    {
        smoothedMix     += 0.005f * (mixTarget - smoothedMix);
        smoothedOutGain += 0.005f * (outGainTarget - smoothedOutGain);

        const float dryGain = std::cos(smoothedMix * 1.5707963f);
        const float wetGain = std::sin(smoothedMix * 1.5707963f);

        for (int ch = 0; ch < outCh; ++ch)
        {
            const float drySmp = mainBus.getSample(ch, n);
            const float wetSmp = wetScratchBuffer.getSample(std::min(ch, 1), n);
            mainBus.setSample(ch, n, (drySmp * dryGain + wetSmp * wetGain) * smoothedOutGain);
        }
    }
}

void EveryverbAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    juce::ValueTree root("EVERYVERB_SESSION");
    juce::MemoryBlock coreState;
    presetManager.writeStateToMemoryBlock(coreState, currentSnapshot);
    root.setProperty("coreBase64", coreState.toBase64Encoding(), nullptr);
    root.appendChild(midiController.serializeMappings(), nullptr);

    if (auto xml = root.createXml())
        juce::AudioProcessor::copyXmlToBinary(*xml, destData);
}

void EveryverbAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (auto xml = juce::AudioProcessor::getXmlFromBinary(data, sizeInBytes))
    {
        const auto root = juce::ValueTree::fromXml(*xml);
        if (root.hasType("EVERYVERB_SESSION"))
        {
            juce::MemoryBlock coreState;
            if (coreState.fromBase64Encoding(root.getProperty("coreBase64").toString()))
                presetManager.readStateFromMemoryBlock(coreState.getData(),
                                                       static_cast<int>(coreState.getSize()));

            midiController.deserializeMappings(root.getChildWithName("MIDI_MAPPINGS"));
            return;
        }
    }

    presetManager.readStateFromMemoryBlock(data, sizeInBytes);
}

juce::AudioProcessorEditor* EveryverbAudioProcessor::createEditor()
{
    return new EveryverbEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new EveryverbAudioProcessor();
}
