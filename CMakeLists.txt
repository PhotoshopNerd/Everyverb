cmake_minimum_required(VERSION 3.22)

project(Everyverb VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS deployment version")
endif()

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.4
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(JUCE)

# ==============================================================================
# Main Plugin Target (VST3, AU, Standalone)
# ==============================================================================
if(APPLE)
    set(EVERYVERB_FORMATS VST3 AU Standalone)
else()
    set(EVERYVERB_FORMATS VST3 Standalone)
endif()

juce_add_plugin(Everyverb
    COMPANY_NAME                "Everyverb Audio"
    COMPANY_WEBSITE             "https://everyverb.audio"
    COMPANY_EMAIL               "support@everyverb.audio"
    BUNDLE_ID                   "com.everyverbaudio.everyverb"
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    PLUGIN_MANUFACTURER_CODE    Evrb
    PLUGIN_CODE                 Evb1
    FORMATS                     ${EVERYVERB_FORMATS}
    PRODUCT_NAME                "Everyverb"
)

set(EVERYVERB_CORE_SOURCES
    Source/PluginProcessor.h
    Source/PluginProcessor.cpp
    Source/PluginEditor.h
    Source/PluginEditor.cpp

    # Modular DSP Graph, Modulation & Mashup Engines
    Source/DSP/NodeFactory.h
    Source/DSP/DynamicReverbGraph.h
    Source/DSP/ModulationMatrix.h
    Source/DSP/ChoirVerbNode.h
    Source/DSP/OttVerbNode.h
    Source/DSP/OrbitVerbNode.h
    Source/DSP/StepVerbNode.h

    # APVTS Layout, MIDI Control, Factory Presets & Serialization
    Source/State/EveryverbState.h
    Source/State/MidiControlManager.h
    Source/State/FactoryPresetBank.h
    Source/State/PresetManager.h

    # Modular Canvas, Picker, Macros, Modulation & Inspector UI
    Source/UI/NodeThemeLookAndFeel.h
    Source/UI/StepSequencerGridComponent.h
    Source/UI/NodeInspectorPanel.h
    Source/UI/ModulationPanelComponent.h
    Source/UI/AddNodePickerComponent.h
    Source/UI/NodeMatrixComponent.h
    Source/UI/MacroStripComponent.h
    Source/UI/MidiLearnBannerComponent.h
)

target_sources(Everyverb PRIVATE ${EVERYVERB_CORE_SOURCES})

target_include_directories(Everyverb
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/Source"
)

target_compile_definitions(Everyverb
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_MODAL_LOOPS_PERMITTED=0
)

target_link_libraries(Everyverb
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

# ==============================================================================
# Automated Unit Test Runner Target
# ==============================================================================
juce_add_console_app(EveryverbTests
    PRODUCT_NAME "EveryverbTests"
)

target_sources(EveryverbTests
    PRIVATE
        Tests/TestMain.cpp
        Tests/EveryverbUnitTests.h
        ${EVERYVERB_CORE_SOURCES}
)

target_include_directories(EveryverbTests
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/Source"
        "${CMAKE_CURRENT_SOURCE_DIR}/Tests"
)

target_compile_definitions(EveryverbTests
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_MODAL_LOOPS_PERMITTED=0
        JucePlugin_Name="Everyverb"
        JucePlugin_Manufacturer="Everyverb Audio"
        JucePlugin_ManufacturerCode=0x45767262
        JucePlugin_PluginCode=0x45766231
)

target_link_libraries(EveryverbTests
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)
