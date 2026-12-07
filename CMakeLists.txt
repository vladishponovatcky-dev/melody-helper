cmake_minimum_required(VERSION 3.22)
project(MelodyHelper VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE: либо локальная папка (-DJUCE_DIR=...), либо скачивается автоматически
if(JUCE_DIR)
    add_subdirectory(${JUCE_DIR} juce)
else()
    include(FetchContent)
    FetchContent_Declare(juce
        URL https://github.com/juce-framework/JUCE/archive/refs/tags/8.0.10.zip)
    FetchContent_MakeAvailable(juce)
endif()

juce_add_plugin(MelodyHelper
    COMPANY_NAME "Vladislav"
    PLUGIN_MANUFACTURER_CODE Vlad
    PLUGIN_CODE MlHp
    PRODUCT_NAME "Melody Helper"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES Instrument Tools
    FORMATS VST3)

file(GLOB MH_SAMPLES ${CMAKE_CURRENT_SOURCE_DIR}/Samples/*.flac)
file(GLOB MH_FONTS ${CMAKE_CURRENT_SOURCE_DIR}/Fonts/*.ttf)
juce_add_binary_data(MelodyHelperData SOURCES FLScript/MelodyHelper.pyscript.in ${MH_SAMPLES} ${MH_FONTS})
target_link_libraries(MelodyHelper PRIVATE MelodyHelperData)

target_sources(MelodyHelper PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/Analyzer.cpp
    Source/Generator.cpp
    Source/Chords.cpp
    Source/ChordLane.cpp
    Source/Sounds.cpp
    Source/LineGen.cpp Source/VoiceToMidi.cpp Source/VoiceRecorder.cpp Source/SynthHost.cpp Source/Moods.cpp Source/MelodyShape.cpp)

target_compile_definitions(MelodyHelper PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_PLUGINHOST_VST3=1)

if(MSVC)
    target_compile_options(MelodyHelper PRIVATE /utf-8)
endif()

target_link_libraries(MelodyHelper
    PRIVATE juce::juce_audio_utils juce::juce_audio_devices
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

option(MH_TESTS "Build tests" OFF)
if(MH_TESTS)
    juce_add_console_app(MelodyHelperTests PRODUCT_NAME "MelodyHelperTests")
    target_sources(MelodyHelperTests PRIVATE Tests/test_main.cpp Source/PluginProcessor.cpp Source/Analyzer.cpp Source/Generator.cpp Source/PluginEditor.cpp Source/Chords.cpp Source/ChordLane.cpp Source/Sounds.cpp Source/LineGen.cpp Source/VoiceToMidi.cpp Source/VoiceRecorder.cpp Source/SynthHost.cpp Source/Moods.cpp Source/MelodyShape.cpp)
    target_compile_definitions(MelodyHelperTests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_PLUGINHOST_VST3=1 JucePlugin_Name="Melody Helper")
    target_link_libraries(MelodyHelperTests PRIVATE MelodyHelperData juce::juce_audio_utils juce::juce_audio_processors juce::juce_recommended_config_flags)
endif()
