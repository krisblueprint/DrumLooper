cmake_minimum_required(VERSION 3.22)
project(DrumLooper VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.6
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(DrumLooper
    COMPANY_NAME "Blue-Print"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    PLUGIN_MANUFACTURER_CODE Jnaa
    PLUGIN_CODE Drlp
    FORMATS VST3 Standalone
    PRODUCT_NAME "DrumLooper_v1.0"
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(DrumLooper PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/BuiltInDrums.h
    Source/PluginEditor.cpp
    Source/PluginEditor.h)

target_compile_definitions(DrumLooper PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(DrumLooper
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_formats
        juce::juce_audio_processors
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
