#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "../DSP/NodeFactory.h"
#include "NodeThemeLookAndFeel.h"
#include <functional>
#include <memory>
#include <vector>

namespace Everyverb
{

class AddNodePickerComponent : public juce::Component
{
public:
    std::function<void(ReverbNodeType type, const juce::String& defaultName)> onNodeChosen;
    std::function<void()>                                                     onCloseRequested;

    AddNodePickerComponent()
    {
        headerLabel.setText("ADD REVERB NODE", juce::dontSendNotification);
        headerLabel.setFont(juce::FontOptions(13.0f, juce::Font::bold));
        headerLabel.setColour(juce::Label::textColourId, juce::Colours::white);
        addAndMakeVisible(headerLabel);

        closeBtn.setButtonText("X");
        closeBtn.onClick = [this]
        {
            if (onCloseRequested)
                onCloseRequested();
        };
        addAndMakeVisible(closeBtn);

        viewport.setViewedComponent(&listContainer, false);
        viewport.setScrollBarsShown(true, false);
        addAndMakeVisible(viewport);

        populateCatalog();
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(juce::Colour(0xFF141923));
        g.setColour(juce::Colour(0xFF2D384B));
        g.drawRect(getLocalBounds(), 1);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(10, 10);
        auto top  = area.removeFromTop(26);
        closeBtn.setBounds(top.removeFromRight(26));
        headerLabel.setBounds(top);

        area.removeFromTop(8);
        viewport.setBounds(area);

        int y = 0;
        const int w = area.getWidth() - 12;
        for (auto& item : items)
        {
            if (item.isHeader)
            {
                item.label->setBounds(0, y + 6, w, 20);
                y += 28;
            }
            else
            {
                item.button->setBounds(0, y, w, 28);
                y += 32;
            }
        }
        listContainer.setSize(w, y + 8);
    }

private:
    struct Item
    {
        bool                              isHeader = false;
        std::unique_ptr<juce::Label>      label;
        std::unique_ptr<juce::TextButton> button;
    };

    void addCategory(const juce::String& title)
    {
        Item it;
        it.isHeader = true;
        it.label    = std::make_unique<juce::Label>();
        it.label->setText(title, juce::dontSendNotification);
        it.label->setFont(juce::FontOptions(10.5f, juce::Font::bold));
        it.label->setColour(juce::Label::textColourId, juce::Colour(0xFF8C9BB5));
        listContainer.addAndMakeVisible(*it.label);
        items.push_back(std::move(it));
    }

    void addEngine(const juce::String& name, ReverbNodeType type)
    {
        Item it;
        it.isHeader = false;
        it.button   = std::make_unique<juce::TextButton>(name);

        NodeThemeLookAndFeel tmpLnf;
        tmpLnf.setTheme(getThemeForNodeType(type));
        it.button->setColour(juce::TextButton::buttonColourId, tmpLnf.getCardBgColour());
        it.button->setColour(juce::TextButton::textColourOffId, tmpLnf.getAccentColour());

        it.button->onClick = [this, type, name]
        {
            if (onNodeChosen)
                onNodeChosen(type, name);
        };
        listContainer.addAndMakeVisible(*it.button);
        items.push_back(std::move(it));
    }

    void populateCatalog()
    {
        addCategory("MASHUP LAB");
        addEngine("Choir-Verb", ReverbNodeType::ChoirVerb);
        addEngine("OTT-Verb",   ReverbNodeType::OttVerb);
        addEngine("Orbit-Verb", ReverbNodeType::OrbitVerb);
        addEngine("Step-Verb",  ReverbNodeType::StepVerb);
        addEngine("Fuzz-Verb",  ReverbNodeType::FuzzVerb);

        addCategory("ACOUSTIC SPACES");
        addEngine("Hall",       ReverbNodeType::Hall);
        addEngine("Room",       ReverbNodeType::Room);
        addEngine("Chamber",    ReverbNodeType::Chamber);
        addEngine("Cathedral",  ReverbNodeType::Cathedral);
        addEngine("Stadium",    ReverbNodeType::Stadium);
        addEngine("Orchestral", ReverbNodeType::Orchestral);

        addCategory("ELECTRO-MECHANICAL");
        addEngine("Plate",      ReverbNodeType::Plate);
        addEngine("Spring",     ReverbNodeType::Spring);
        addEngine("Oil Can",    ReverbNodeType::OilCan);
        addEngine("Tape Echo",  ReverbNodeType::TapeEchoVerb);

        addCategory("CREATIVE & ALGORITHMIC");
        addEngine("Shimmer",    ReverbNodeType::Shimmer);
        addEngine("Cloud",      ReverbNodeType::Cloud);
        addEngine("Bloom",      ReverbNodeType::Bloom);
        addEngine("Gated",      ReverbNodeType::Gated);
        addEngine("Dattorro",   ReverbNodeType::Dattorro);
        addEngine("Lexicon 80s",ReverbNodeType::Lexicon80s);

        addCategory("UTILITY");
        addEngine("Gain Trim",  ReverbNodeType::GainTrim);
        addEngine("Tilt EQ",    ReverbNodeType::TiltEQ);
    }

    juce::Label       headerLabel;
    juce::TextButton  closeBtn;
    juce::Viewport    viewport;
    juce::Component   listContainer;
    std::vector<Item> items;
};

} // namespace Everyverb
