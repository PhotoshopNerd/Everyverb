#include "PluginEditor.h"

VintageVerbEditor::VintageVerbEditor(VintageVerbProcessor& p) : AudioProcessorEditor(&p), proc(p) {
    setSize(720, 320);

    addKnob("mix", "MIX");
    addKnob("predelay", "PREDELAY");
    addKnob("decay", "DECAY");
    addKnob("size", "SIZE");
    addKnob("damping", "DAMP");
    addKnob("lowcut", "LOW CUT");
    addKnob("highcut", "HIGH CUT");
    addKnob("modrate", "MOD RATE");
    addKnob("moddepth", "MOD DEPTH");

    modeBox.addItemList({"Concert Hall", "Plate", "Room", "Chamber"}, 1);
    colorBox.addItemList({"1970s", "1980s", "NOW"}, 1);
    colorBox.onChange = [this] { repaint(); };

    addAndMakeVisible(modeBox);
    addAndMakeVisible(colorBox);

    modeAttach  = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(proc.apvts, "mode", modeBox);
    colorAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(proc.apvts, "color", colorBox);
}

void VintageVerbEditor::addKnob(const juce::String& id, const juce::String& name) {
    auto k = std::make_unique<Knob>();
    k->slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    k->slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 60, 18);
    k->label.setText(name, juce::dontSendNotification);
    k->label.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(k->slider);
    addAndMakeVisible(k->label);
    k->attach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc.apvts, id, k->slider);
    knobs.push_back(std::move(k));
}

void VintageVerbEditor::paint(juce::Graphics& g) {
    int colorIdx = colorBox.getSelectedItemIndex();
    juce::Colour bg = (colorIdx == 0) ? juce::Colour(0xFF1F2B4D)  // 1970s Deep Blue
                    : (colorIdx == 1) ? juce::Colour(0xFF2E2240)  // 1980s Synthwave Purple
                                      : juce::Colour(0xFF1E2226); // NOW Slate Grey
    g.fillAll(bg);
    g.setColour(juce::Colours::white);
    g.setFont(juce::Font(juce::FontOptions(22.0f, juce::Font::bold)));
    g.drawText("VINTAGEVERB CLONE", 20, 15, 300, 30, juce::Justification::left);
}

void VintageVerbEditor::resized() {
    modeBox.setBounds(400, 18, 150, 26);
    colorBox.setBounds(560, 18, 130, 26);

    int cols = 5, startX = 25, startY = 75, w = 130, h = 110;
    for (size_t i = 0; i < knobs.size(); ++i) {
        int col = static_cast<int>(i) % cols;
        int row = static_cast<int>(i) / cols;
        knobs[i]->label.setBounds(startX + col * w, startY + row * h, w - 10, 18);
        knobs[i]->slider.setBounds(startX + col * w, startY + row * h + 18, w - 10, 82);
    }
}
