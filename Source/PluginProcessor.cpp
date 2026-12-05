#include "PluginProcessor.h"
#include "PluginEditor.h"

VintageVerbProcessor::VintageVerbProcessor()
    : AudioProcessor(BusesProperties()
        .withInput("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "Parameters", createParameterLayout()) {}

juce::AudioProcessorValueTreeState::ParameterLayout VintageVerbProcessor::createParameterLayout() {
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("mix", 1), "Mix", 0.0f, 1.0f, 0.35f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("predelay", 1), "PreDelay", 0.0f, 500.0f, 20.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("decay", 1), "Decay", 0.1f, 0.98f, 0.75f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("size", 1), "Size", 0.5f, 2.0f, 1.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("damping", 1), "Damping", 0.0f, 0.95f, 0.4f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("lowcut", 1), "Low Cut", 20.0f, 1000.0f, 80.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("highcut", 1), "High Cut", 1000.0f, 20000.0f, 12000.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("modrate", 1), "Mod Rate", 0.1f, 5.0f, 0.8f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("moddepth", 1), "Mod Depth", 0.0f, 1.0f, 0.4f));
    p.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID("mode", 1), "Mode",
        juce::StringArray{"Concert Hall", "Plate", "Room", "Chamber"}, 0));
    p.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID("color", 1), "Color",
        juce::StringArray{"1970s", "1980s", "NOW"}, 0));
    return { p.begin(), p.end() };
}

void VintageVerbProcessor::prepareToPlay(double sampleRate, int) {
    reverb.prepare(sampleRate);
}

void VintageVerbProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) {
    juce::ScopedNoDenormals noDenormals;
    if (buffer.getNumChannels() < 2) return;

    VintageReverbDSP::Params params;
    params.mix        = *apvts.getRawParameterValue("mix");
    params.preDelayMs = *apvts.getRawParameterValue("predelay");
    params.decay      = *apvts.getRawParameterValue("decay");
    params.size       = *apvts.getRawParameterValue("size");
    params.damping    = *apvts.getRawParameterValue("damping");
    params.lowCutHz   = *apvts.getRawParameterValue("lowcut");
    params.highCutHz  = *apvts.getRawParameterValue("highcut");
    params.modRate    = *apvts.getRawParameterValue("modrate");
    params.modDepth   = *apvts.getRawParameterValue("moddepth");
    params.mode       = static_cast<VintageReverbDSP::Mode>(static_cast<int>(*apvts.getRawParameterValue("mode")));
    params.color      = static_cast<VintageReverbDSP::Color>(static_cast<int>(*apvts.getRawParameterValue("color")));

    reverb.setParameters(params);
    reverb.process(buffer.getWritePointer(0), buffer.getWritePointer(1), buffer.getNumSamples());
}

void VintageVerbProcessor::getStateInformation(juce::MemoryBlock& destData) {
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary(*xml, destData);
}

void VintageVerbProcessor::setStateInformation(const void* data, int sizeInBytes) {
    if (auto xml = getXmlFromBinary(data, sizeInBytes)) apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessorEditor* VintageVerbProcessor::createEditor() {
    return new VintageVerbEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new VintageVerbProcessor();
}
