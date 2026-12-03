cmake_minimum_required(VERSION 3.22)

# Static MSVC runtime so the plugin runs without the VC++ redistributable
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(DuckworthDistance VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.4
    GIT_SHALLOW    ON)
FetchContent_MakeAvailable(JUCE)

set(PLUGIN_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND PLUGIN_FORMATS AU)
endif()

juce_add_plugin(Distance
    COMPANY_NAME "Duckworth Audio"
    PLUGIN_MANUFACTURER_CODE Ynam
    PLUGIN_CODE Dst3
    PRODUCT_NAME "Duckworth Distance"
    FORMATS ${PLUGIN_FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Spatial
    AU_MAIN_TYPE kAudioUnitType_Effect)

# Your GUI artwork + the knob caps cut from it, embedded into the plugin
juce_add_binary_data(DistanceBinaryData SOURCES
    Resources/gui.png
    Resources/cap_pre.png
    Resources/cap_width.png
    Resources/cap_dist.png
    Resources/cap_level.png
    Resources/cap_duck.png
    Resources/cap_filter.png)
set_target_properties(DistanceBinaryData PROPERTIES POSITION_INDEPENDENT_CODE TRUE)

target_sources(Distance PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/PluginEditor.cpp
    Source/PluginEditor.h)

target_compile_definitions(Distance PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(Distance
    PRIVATE
        DistanceBinaryData
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
