#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "EveryverbState.h"
#include "FactoryPresetBank.h"
#include <functional>

namespace Everyverb
{

class PresetManager
{
public:
    std::function<void(const GraphSnapshot& newGraph, const juce::String& presetName)> onGraphLoaded;

    explicit PresetManager(juce::AudioProcessorValueTreeState& apvtsRef)
        : apvts(apvtsRef)
    {
        currentPresetName = "1982 Blade Synth Choir";
    }

    juce::String getCurrentPresetName() const noexcept { return currentPresetName; }

    juce::File getUserPresetsDirectory() const
    {
        auto dir = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                       .getChildFile("Everyverb")
                       .getChildFile("Presets");
        if (!dir.exists())
            dir.createDirectory();
        return dir;
    }

    juce::StringArray getUserPresetNames() const
    {
        juce::StringArray names;
        const auto dir = getUserPresetsDirectory();
        for (const auto& f : dir.findChildFiles(juce::File::findFiles, false, "*.everyverb"))
            names.add(f.getFileNameWithoutExtension());
        names.sort(true);
        return names;
    }

    bool loadFactoryPresetById(const juce::String& presetId)
    {
        const auto* entry = FactoryPresetBank::getInstance().findById(presetId);
        if (entry == nullptr)
            return false;

        FactoryPresetBank::applyGlobalsToAPVTS(*entry, apvts);
        currentPresetName = entry->name;

        if (onGraphLoaded)
            onGraphLoaded(entry->graph, currentPresetName);
        return true;
    }

    bool saveUserPreset(const juce::String& presetName, const GraphSnapshot& snapshot)
    {
        const auto safeName = juce::File::createLegalFileName(presetName.trim());
        if (safeName.isEmpty())
            return false;

        juce::ValueTree root(StateIDs::rootState);
        root.setProperty("presetName", safeName, nullptr);
        root.appendChild(apvts.copyState(), nullptr);
        root.appendChild(EveryverbState::serializeGraph(snapshot), nullptr);

        if (auto xml = root.createXml())
        {
            const auto targetFile = getUserPresetsDirectory().getChildFile(safeName + ".everyverb");
            if (xml->writeTo(targetFile))
            {
                currentPresetName = safeName;
                return true;
            }
        }
        return false;
    }

    bool loadUserPreset(const juce::String& presetName)
    {
        const auto targetFile = getUserPresetsDirectory().getChildFile(presetName + ".everyverb");
        if (!targetFile.existsAsFile())
            return false;

        if (auto xml = juce::parseXML(targetFile))
        {
            const auto root = juce::ValueTree::fromXml(*xml);
            if (root.isValid() && root.hasType(StateIDs::rootState))
            {
                const auto paramTree = root.getChildWithName(apvts.state.getType());
                if (paramTree.isValid())
                    apvts.replaceState(paramTree);

                const auto graphTree = root.getChildWithName(StateIDs::graphNode);
                const auto snap = EveryverbState::deserializeGraph(graphTree);
                currentPresetName = root.getProperty("presetName", presetName).toString();

                if (onGraphLoaded)
                    onGraphLoaded(snap, currentPresetName);
                return true;
            }
        }
        return false;
    }

    void writeStateToMemoryBlock(juce::MemoryBlock& destData, const GraphSnapshot& snapshot) const
    {
        juce::ValueTree root(StateIDs::rootState);
        root.setProperty("presetName", currentPresetName, nullptr);
        root.appendChild(apvts.copyState(), nullptr);
        root.appendChild(EveryverbState::serializeGraph(snapshot), nullptr);

        if (auto xml = root.createXml())
            juce::AudioProcessor::copyXmlToBinary(*xml, destData);
    }

    void readStateFromMemoryBlock(const void* data, int sizeInBytes)
    {
        if (auto xml = juce::AudioProcessor::getXmlFromBinary(data, sizeInBytes))
        {
            const auto root = juce::ValueTree::fromXml(*xml);
            if (root.isValid() && root.hasType(StateIDs::rootState))
            {
                const auto paramTree = root.getChildWithName(apvts.state.getType());
                if (paramTree.isValid())
                    apvts.replaceState(paramTree);

                const auto graphTree = root.getChildWithName(StateIDs::graphNode);
                const auto snap = EveryverbState::deserializeGraph(graphTree);
                currentPresetName = root.getProperty("presetName", currentPresetName).toString();

                if (onGraphLoaded)
                    onGraphLoaded(snap, currentPresetName);
            }
        }
    }

private:
    juce::AudioProcessorValueTreeState& apvts;
    juce::String                        currentPresetName;
};

} // namespace Everyverb
