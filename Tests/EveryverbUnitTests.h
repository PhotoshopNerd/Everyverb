#pragma once
#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "../Source/PluginProcessor.h"
#include "../Source/DSP/DynamicReverbGraph.h"
#include "../Source/DSP/ChoirVerbNode.h"
#include "../Source/State/EveryverbState.h"
#include "../Source/State/MidiControlManager.h"
#include "../Source/State/FactoryPresetBank.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <vector>

#if defined(_WIN32)
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
#elif defined(__APPLE__)
 #include <CoreFoundation/CoreFoundation.h>
#endif

namespace Everyverb
{

class EveryverbValidationTests final : public juce::UnitTest
{
public:
    EveryverbValidationTests()
        : juce::UnitTest("Everyverb Core DSP, Graph, MIDI & Preset Validation", "Everyverb")
    {
    }

    void runTest() override
    {
        testTopologicalCycleRejection();
        testSampleRateAndBufferSizeResilience();
        testDenormalAndSilentBufferSafety();
        testFactoryPresetBankAndSerialization();
        testMidiCCAndMidiLearn();
        testMidiPerformanceSourcesAndMacros();
        testMidiProgramChangeAndBankSelect();
    }

private:
    static bool bufferIsFiniteAndDenormalFree(const juce::AudioBuffer<float>& buf, int numSamples) noexcept
    {
        for (int ch = 0; ch < buf.getNumChannels(); ++ch)
        {
            const float* ptr = buf.getReadPointer(ch);
            for (int n = 0; n < numSamples; ++n)
            {
                const float s = ptr[n];
                if (!std::isfinite(s) || std::fpclassify(s) == FP_SUBNORMAL)
                    return false;
            }
        }
        return true;
    }

    static float computePeakAbs(const juce::AudioBuffer<float>& buf, int numSamples) noexcept
    {
        float peak = 0.0f;
        for (int ch = 0; ch < buf.getNumChannels(); ++ch)
        {
            const float* ptr = buf.getReadPointer(ch);
            for (int n = 0; n < numSamples; ++n)
                peak = std::max(peak, std::abs(ptr[n]));
        }
        return peak;
    }

    static void pumpMessageLoopOnce()
    {
#if defined(_WIN32)
        MSG msg;
        while (::PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE))
        {
            ::TranslateMessage(&msg);
            ::DispatchMessage(&msg);
        }
        juce::Thread::sleep(5);
#elif defined(__APPLE__)
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.005, true);
#else
        juce::Thread::sleep(5);
#endif
    }

    static bool waitForCondition(const std::function<bool()>& predicate, int timeoutMs = 200)
    {
        const double deadline = juce::Time::getMillisecondCounterHiRes() + static_cast<double>(timeoutMs);
        while (juce::Time::getMillisecondCounterHiRes() < deadline)
        {
            pumpMessageLoopOnce();
            if (predicate())
                return true;
        }
        pumpMessageLoopOnce();
        return predicate();
    }

    void testTopologicalCycleRejection()
    {
        beginTest("Topological Cycle Rejection & Diamond DAG Routing");

        DynamicReverbGraph graph;
        graph.prepare(48000.0, 512);

        const int n1 = graph.addNode(ReverbNodeType::Room);
        const int n2 = graph.addNode(ReverbNodeType::Plate);
        const int n3 = graph.addNode(ReverbNodeType::Hall);

        expect(n1 > 0 && n2 > 0 && n3 > 0, "Nodes should receive valid positive IDs");

        expect(!graph.connect(n1, n1), "Self-loop must be rejected");
        expect(!graph.connect(DynamicReverbGraph::GraphOutputId, n1), "Output cannot source audio");
        expect(!graph.connect(n1, DynamicReverbGraph::GraphInputId), "Input cannot sink audio");

        expect(graph.connect(DynamicReverbGraph::GraphInputId, n1));
        expect(graph.connect(n1, n2));
        expect(graph.connect(n1, n3));
        expect(graph.connect(n2, DynamicReverbGraph::GraphOutputId));
        expect(graph.connect(n3, DynamicReverbGraph::GraphOutputId));

        expect(!graph.connect(n2, n1), "Direct 2-node cycle must be rejected");

        const int n4 = graph.addNode(ReverbNodeType::Chamber);
        expect(graph.connect(n3, n4));
        expect(!graph.connect(n4, n1), "Multi-hop cycle must be rejected");

        juce::AudioBuffer<float> dry(2, 256);
        juce::AudioBuffer<float> wet(2, 256);
        dry.clear();
        dry.setSample(0, 0, 0.8f);
        dry.setSample(1, 0, 0.8f);

        float diamondPeak = 0.0f;
        for (int b = 0; b < 80; ++b)
        {
            if (b > 0)
                dry.clear();
            graph.process(dry, wet, 256);
            expect(bufferIsFiniteAndDenormalFree(wet, 256), "Output after cycle rejection must be valid");
            diamondPeak = std::max(diamondPeak, computePeakAbs(wet, 256));
        }
        expect(diamondPeak > 0.001f, "Valid diamond paths must pass signal after cycle rejection");
    }

    void testSampleRateAndBufferSizeResilience()
    {
        beginTest("Sample-Rate (44.1k-96k) & Variable Block Size Resilience");

        constexpr std::array<double, 4> sampleRates { 44100.0, 48000.0, 88200.0, 96000.0 };
        constexpr std::array<int, 5>    blockSizes  { 32, 64, 256, 512, 2048 };
        constexpr std::array<ReverbNodeType, 8> engines {
            ReverbNodeType::ChoirVerb,
            ReverbNodeType::OttVerb,
            ReverbNodeType::OrbitVerb,
            ReverbNodeType::StepVerb,
            ReverbNodeType::Hall,
            ReverbNodeType::Plate,
            ReverbNodeType::Spring,
            ReverbNodeType::Cathedral
        };

        for (double sr : sampleRates)
        {
            for (int blockSize : blockSizes)
            {
                for (auto engineType : engines)
                {
                    auto node = NodeFactory::create(engineType);
                    expect(node != nullptr, "NodeFactory returned nullptr");
                    node->prepare(sr, blockSize);

                    juce::AudioBuffer<float> in(2, blockSize);
                    juce::AudioBuffer<float> out(2, blockSize);
                    in.clear();
                    in.setSample(0, 0, 0.9f);
                    in.setSample(1, 0, -0.9f);

                    const int numBlocks = std::max(8, static_cast<int>(std::ceil((sr * 0.12) / static_cast<double>(blockSize))));
                    float maxTailPeak = 0.0f;
                    for (int b = 0; b < numBlocks; ++b)
                    {
                        if (b > 0)
                            in.clear();

                        node->process(in, out, blockSize);
                        expect(bufferIsFiniteAndDenormalFree(out, blockSize),
                               "Non-finite or subnormal output detected at SR=" + juce::String(sr));
                        maxTailPeak = std::max(maxTailPeak, computePeakAbs(out, blockSize));
                    }

                    expect(maxTailPeak > 0.0005f,
                           "Engine produced silence at SR=" + juce::String(sr)
                               + " Block=" + juce::String(blockSize));
                }
            }
        }
    }

    void testDenormalAndSilentBufferSafety()
    {
        beginTest("Silent-Buffer Denormal Safety & High-Feedback Limiter");

        DynamicReverbGraph graph;
        constexpr double sr = 48000.0;
        constexpr int block = 512;
        graph.prepare(sr, block);

        const int orbitId = graph.addNode(ReverbNodeType::OrbitVerb);
        const int choirId = graph.addNode(ReverbNodeType::ChoirVerb);
        const int ottId   = graph.addNode(ReverbNodeType::OttVerb);

        expect(graph.connect(DynamicReverbGraph::GraphInputId, orbitId));
        expect(graph.connect(orbitId, choirId));
        expect(graph.connect(choirId, ottId));
        expect(graph.connect(ottId, DynamicReverbGraph::GraphOutputId));
        graph.setGlobalFeedback(0.95f);

        juce::AudioBuffer<float> dry(2, block);
        juce::AudioBuffer<float> wet(2, block);

        for (int n = 0; n < block; ++n)
        {
            const float burst = std::sin(0.15f * static_cast<float>(n)) * 0.95f;
            dry.setSample(0, n, burst);
            dry.setSample(1, n, -burst);
        }
        graph.process(dry, wet, block);

        dry.clear();
        for (int b = 0; b < 750; ++b)
        {
            graph.process(dry, wet, block);
            expect(bufferIsFiniteAndDenormalFree(wet, block),
                   "Denormal/NaN/Inf occurred during silent decay at block " + juce::String(b));

            const float peak = computePeakAbs(wet, block);
            expect(peak < 4.5f, "Feedback runaway exceeded limiter ceiling: peak=" + juce::String(peak));
        }
    }

    void testFactoryPresetBankAndSerialization()
    {
        beginTest("FactoryPresetBank (140+ Presets) & XML/Binary Round-Trip");

        const auto& bank = FactoryPresetBank::getInstance();
        const auto& allPresets = bank.getAllPresets();

        expect(bank.getPresetsForEngine(ReverbNodeType::ChoirVerb).size() >= 35, "Expected >= 35 Choir-Verb presets");
        expect(bank.getPresetsForEngine(ReverbNodeType::OttVerb).size()   >= 35, "Expected >= 35 OTT-Verb presets");
        expect(bank.getPresetsForEngine(ReverbNodeType::OrbitVerb).size() >= 35, "Expected >= 35 Orbit-Verb presets");
        expect(bank.getPresetsForEngine(ReverbNodeType::StepVerb).size()  >= 35, "Expected >= 35 Step-Verb presets");

        EveryverbAudioProcessor processor;
        processor.prepareToPlay(48000.0, 256);

        juce::AudioBuffer<float> ioBuffer(2, 256);
        juce::MidiBuffer emptyMidi;

        for (const auto& entry : allPresets)
        {
            const auto tree = EveryverbState::serializeGraph(entry.graph);
            auto xml = tree.createXml();
            expect(xml != nullptr, "Failed to generate XML for preset " + entry.id);

            auto parsedXml = juce::parseXML(xml->toString());
            expect(parsedXml != nullptr, "Failed to re-parse XML for preset " + entry.id);

            const auto restoredSnap = EveryverbState::deserializeGraph(juce::ValueTree::fromXml(*parsedXml));
            expectEquals(static_cast<int>(restoredSnap.nodes.size()),
                         static_cast<int>(entry.graph.nodes.size()),
                         "Node count mismatch after XML round-trip on " + entry.id);
            expectEquals(static_cast<int>(restoredSnap.cables.size()),
                         static_cast<int>(entry.graph.cables.size()),
                         "Cable count mismatch after XML round-trip on " + entry.id);
            expectEquals(static_cast<int>(restoredSnap.modRoutes.size()),
                         static_cast<int>(entry.graph.modRoutes.size()),
                         "ModRoute count mismatch after XML round-trip on " + entry.id);

            expect(processor.getPresetManager().loadFactoryPresetById(entry.id),
                   "Processor failed to load factory preset " + entry.id);

            juce::MemoryBlock stateBlob;
            processor.getStateInformation(stateBlob);
            expect(stateBlob.getSize() > 0, "Empty DAW state blob for " + entry.id);
            processor.setStateInformation(stateBlob.getData(), static_cast<int>(stateBlob.getSize()));

            ioBuffer.clear();
            ioBuffer.setSample(0, 0, 0.75f);
            ioBuffer.setSample(1, 0, 0.75f);

            processor.processBlock(ioBuffer, emptyMidi);
            expect(bufferIsFiniteAndDenormalFree(ioBuffer, 256),
                   "Processor produced invalid samples on preset " + entry.id);
        }
    }

    void testMidiCCAndMidiLearn()
    {
        beginTest("MIDI Learn, CC Range Scaling & Mapping ValueTree Round-Trip");

        EveryverbAudioProcessor processor;
        processor.prepareToPlay(48000.0, 256);

        auto& midiCtrl = processor.getMidiController();
        auto& apvts    = processor.getAPVTS();

        juce::AudioBuffer<float> audioBuf(2, 256);
        juce::MidiBuffer midiBuf;

        midiCtrl.armLearnForGlobalParam(ParamIDs::dryWetMix);
        expect(midiCtrl.isLearnArmed(), "MIDI Learn should be armed");

        audioBuf.clear();
        midiBuf.clear();
        midiBuf.addEvent(juce::MidiMessage::controllerEvent(1, 120, 0), 0);
        processor.processBlock(audioBuf, midiBuf);
        expect(midiCtrl.isLearnArmed(), "CC 120 must not trigger MIDI Learn capture");

        midiBuf.clear();
        midiBuf.addEvent(juce::MidiMessage::controllerEvent(3, 74, 100), 4);
        processor.processBlock(audioBuf, midiBuf);
        expect(!midiCtrl.isLearnArmed(), "MIDI Learn should disarm immediately upon receiving CC 74");

        const bool globalBound = waitForCondition([&]
        {
            return midiCtrl.findMappingForGlobalParam(ParamIDs::dryWetMix) != nullptr;
        });
        expect(globalBound, "Global Dry/Wet Mix should be bound after MIDI Learn");

        const float preCh5Mix = apvts.getRawParameterValue(ParamIDs::dryWetMix)->load();
        expect(preCh5Mix > 0.30f && preCh5Mix < 0.40f,
               "Initial dryWetMix before non-matching channel CC should remain at default (~0.35f)");

        midiBuf.clear();
        midiBuf.addEvent(juce::MidiMessage::controllerEvent(5, 74, 0), 0);
        processor.processBlock(audioBuf, midiBuf);
        waitForCondition([] { return false; }, 20);
        const float postCh5Mix = apvts.getRawParameterValue(ParamIDs::dryWetMix)->load();
        expect(std::abs(postCh5Mix - preCh5Mix) < 0.005f,
               "CC on non-matching MIDI channel must be ignored");

        midiBuf.clear();
        midiBuf.addEvent(juce::MidiMessage::controllerEvent(3, 74, 64), 0);
        processor.processBlock(audioBuf, midiBuf);

        const float expectedMix = 64.0f / 127.0f;
        const bool mixUpdated = waitForCondition([&]
        {
            return std::abs(apvts.getRawParameterValue(ParamIDs::dryWetMix)->load() - expectedMix) < 0.01f;
        });
        expect(mixUpdated, "Global Dry/Wet Mix did not update from learned CC 74");

        const int targetNodeId = 1;
        const int shimmerParam = ChoirVerbNode::Shimmer;
        midiCtrl.armLearnForNodeParam(targetNodeId, shimmerParam);

        midiBuf.clear();
        midiBuf.addEvent(juce::MidiMessage::controllerEvent(1, 21, 127), 0);
        processor.processBlock(audioBuf, midiBuf);

        const bool nodeBound = waitForCondition([&]
        {
            return midiCtrl.findMappingForNodeParam(targetNodeId, shimmerParam) != nullptr;
        });
        expect(nodeBound, "Modular node parameter should bind via MIDI Learn");

        MidiCCMapping scaledMap;
        scaledMap.midiChannel   = 0;
        scaledMap.ccNumber      = 21;
        scaledMap.targetKind    = MidiTargetKind::NodeParam;
        scaledMap.targetNodeId  = targetNodeId;
        scaledMap.targetParamId = shimmerParam;
        scaledMap.minRange      = 0.25f;
        scaledMap.maxRange      = 0.75f;
        scaledMap.enabled       = true;
        midiCtrl.addOrReplaceMapping(scaledMap);

        midiBuf.clear();
        midiBuf.addEvent(juce::MidiMessage::controllerEvent(2, 21, 0), 0);
        processor.processBlock(audioBuf, midiBuf);

        const bool scaledLowOk = waitForCondition([&]
        {
            for (const auto& d : processor.getNodeDescriptors(targetNodeId))
                if (d.paramId == shimmerParam)
                    return std::abs(d.normalizedValue - 0.25f) < 0.005f;
            return false;
        });
        expect(scaledLowOk, "CC value 0 should scale to minRange 0.25f");

        const auto mapTree = midiCtrl.serializeMappings();
        auto mapXml = mapTree.createXml();
        expect(mapXml != nullptr, "Failed to serialize MIDI_MAPPINGS to XML");

        midiCtrl.clearAllMappings();
        auto reparsedXml = juce::parseXML(mapXml->toString());
        expect(reparsedXml != nullptr);
        midiCtrl.deserializeMappings(juce::ValueTree::fromXml(*reparsedXml));

        expect(midiCtrl.findMappingForGlobalParam(ParamIDs::dryWetMix) != nullptr,
               "Restored mappings must preserve global CC 74");
    }

    void testMidiPerformanceSourcesAndMacros()
    {
        beginTest("MIDI Performance Sources (Pitch Bend/Mod/AT/Vel) & Macros 1-8");

        EveryverbAudioProcessor processor;
        processor.prepareToPlay(48000.0, 256);

        auto& midiCtrl = processor.getMidiController();
        auto& apvts    = processor.getAPVTS();

        juce::AudioBuffer<float> audioBuf(2, 256);
        juce::MidiBuffer midiBuf;

        const uint32_t prevNotes = midiCtrl.getNoteTriggerCount();
        midiBuf.addEvent(juce::MidiMessage::controllerEvent(1, 1, 96), 0);
        midiBuf.addEvent(juce::MidiMessage::pitchWheel(1, 16383), 2);
        midiBuf.addEvent(juce::MidiMessage::channelPressureChange(1, 110), 4);
        midiBuf.addEvent(juce::MidiMessage::noteOn(1, 60, 0.80f), 6);

        audioBuf.clear();
        audioBuf.setSample(0, 0, 0.6f);
        audioBuf.setSample(1, 0, 0.6f);
        processor.processBlock(audioBuf, midiBuf);

        expectWithinAbsoluteError(midiCtrl.getModWheel(), 96.0f / 127.0f, 1.0e-4f);
        expectWithinAbsoluteError(midiCtrl.getPitchBend(), 1.0f, 0.001f);
        expectWithinAbsoluteError(midiCtrl.getAftertouch(), 110.0f / 127.0f, 1.0e-4f);
        expectWithinAbsoluteError(midiCtrl.getLastVelocity(), 0.80f, 0.01f);
        expectEquals(static_cast<int>(midiCtrl.getNoteTriggerCount()), static_cast<int>(prevNotes + 1u));

        for (int m = 0; m < 8; ++m)
        {
            const char* macroId = ParamIDs::allMacros[static_cast<size_t>(m)];
            auto* param = apvts.getParameter(macroId);
            expect(param != nullptr, "Missing APVTS parameter: " + juce::String(macroId));
            if (param != nullptr)
                param->setValueNotifyingHost(0.1f * static_cast<float>(m + 1));
        }

        NodeModRoute macro1Route;
        macro1Route.slotIndex     = 1;
        macro1Route.source        = ModSource::Macro1;
        macro1Route.targetNodeId  = 1;
        macro1Route.targetParamId = ChoirVerbNode::Decay;
        macro1Route.depth         = 0.75f;
        macro1Route.enabled       = true;
        processor.setNodeModRoute(macro1Route);

        midiBuf.clear();
        for (int b = 0; b < 6; ++b)
        {
            if (b > 0)
                audioBuf.clear();
            processor.processBlock(audioBuf, midiBuf);
            expect(bufferIsFiniteAndDenormalFree(audioBuf, 256),
                   "Macro & MIDI modulation produced non-finite/subnormal output");
        }
    }

    void testMidiProgramChangeAndBankSelect()
    {
        beginTest("MIDI Program Change & Bank Select Preset Switching");

        EveryverbAudioProcessor processor;
        processor.prepareToPlay(48000.0, 256);

        const auto& allFactory = FactoryPresetBank::getInstance().getAllPresets();
        expect(allFactory.size() >= 141, "Expected 140 engine presets + multi-node showcase rig");

        juce::AudioBuffer<float> audioBuf(2, 256);
        juce::MidiBuffer midiBuf;

        midiBuf.addEvent(juce::MidiMessage::controllerEvent(1, 32, 0), 0);
        midiBuf.addEvent(juce::MidiMessage::programChange(1, 0), 2);
        processor.processBlock(audioBuf, midiBuf);

        const auto expectedFirst = allFactory[0].name;
        const bool loadedFirst = waitForCondition([&]
        {
            return processor.getPresetManager().getCurrentPresetName() == expectedFirst;
        });
        expect(loadedFirst, "Program Change 0 should load " + expectedFirst);

        if (allFactory.size() > 140)
        {
            midiBuf.clear();
            midiBuf.addEvent(juce::MidiMessage::controllerEvent(1, 32, 1), 0);
            midiBuf.addEvent(juce::MidiMessage::programChange(1, 12), 2);
            processor.processBlock(audioBuf, midiBuf);

            const auto expectedBank1 = allFactory[140].name;
            const bool loadedBank1 = waitForCondition([&]
            {
                return processor.getPresetManager().getCurrentPresetName() == expectedBank1;
            });
            expect(loadedBank1, "Bank LSB 1 + PC 12 should load " + expectedBank1);
        }
    }
};

static EveryverbValidationTests globalEveryverbTests;

} // namespace Everyverb
