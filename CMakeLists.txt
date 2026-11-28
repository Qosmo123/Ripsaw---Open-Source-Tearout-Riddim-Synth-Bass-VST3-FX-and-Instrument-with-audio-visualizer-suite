cmake_minimum_required(VERSION 3.22)
project(Ripsaw VERSION 1.0.2)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Link the MSVC runtime statically so the plugin and apps run without the VC++ redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 9.0.6
    GIT_SHALLOW ON)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(Ripsaw
    COMPANY_NAME "Ripsaw Audio"
    PLUGIN_MANUFACTURER_CODE Rpsw
    PLUGIN_CODE Rps1
    FORMATS VST3 Standalone
    PRODUCT_NAME "Ripsaw"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    VST3_CATEGORIES Fx Distortion
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(Ripsaw PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(Ripsaw PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(Ripsaw
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_opengl
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Companion Instrument build: drops straight onto MIDI tracks in Ableton Live
juce_add_plugin(RipsawSynth
    COMPANY_NAME "Ripsaw Audio"
    PLUGIN_MANUFACTURER_CODE Rpsw
    PLUGIN_CODE Rps2
    FORMATS VST3
    PRODUCT_NAME "Ripsaw Synth"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    VST3_CATEGORIES Instrument Synth
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(RipsawSynth PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(RipsawSynth PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(RipsawSynth
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_opengl
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Offline engine test: runs every preset (and the Forge generator) through the DSP
add_executable(RipsawTest Tests/EngineTest.cpp)
target_include_directories(RipsawTest PRIVATE $<TARGET_PROPERTY:Ripsaw,INCLUDE_DIRECTORIES>)
target_compile_definitions(RipsawTest PRIVATE $<TARGET_PROPERTY:Ripsaw,COMPILE_DEFINITIONS>)
target_link_libraries(RipsawTest PRIVATE Ripsaw)

# Ripsaw Visuals: the particle visualizer as its own app, listening to any audio input
juce_add_gui_app(RipsawVisuals
    PRODUCT_NAME "Ripsaw Visuals"
    COMPANY_NAME "Ripsaw Audio")
target_sources(RipsawVisuals PRIVATE Visuals/Main.cpp)
target_compile_definitions(RipsawVisuals PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:RipsawVisuals,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:RipsawVisuals,JUCE_VERSION>")
target_link_libraries(RipsawVisuals
    PRIVATE
        juce::juce_audio_utils
        juce::juce_opengl
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
