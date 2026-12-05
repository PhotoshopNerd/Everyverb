#pragma once
#include "PluginProcessor.h"

class VintageVerbEditor : public juce::AudioProcessorEditor {
public:
    explicit VintageVerbEditor(VintageVerbProcessor&);
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    VintageVerbProcessor& proc;
    struct Knob {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attach;
    };

    std::vector<std::unique_ptr<Knob>> knobs;
    juce::ComboBox modeBox, colorBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modeAttach, colorAttach;

    void addKnob(const juce::String& id, const juce::String& name);
};
