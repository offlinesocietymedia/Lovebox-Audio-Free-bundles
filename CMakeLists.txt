cmake_minimum_required(VERSION 3.22)
project(LoveboxAudio VERSION 1.0.0)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "")

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.6
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

set(PLUGIN_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND PLUGIN_FORMATS AU)
endif()
set(LOVEBOX_FORMATS ${PLUGIN_FORMATS})

juce_add_plugin(Radiator
    COMPANY_NAME "Lovebox Audio"
    PLUGIN_MANUFACTURER_CODE Lvbx
    PLUGIN_CODE Rad1
    FORMATS ${PLUGIN_FORMATS}
    PRODUCT_NAME "Lovebox Radiator"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Fx Distortion
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(Radiator PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/PluginEditor.cpp
    Source/PluginEditor.h)

juce_add_binary_data(RadiatorAssets SOURCES
    Assets/frame.png Assets/knob.png
    Assets/radiator_0.png Assets/radiator_1.png Assets/radiator_2.png Assets/radiator_3.png Assets/radiator_4.png
    Assets/mascot_0.png Assets/mascot_1.png Assets/mascot_2.png Assets/mascot_3.png Assets/mascot_4.png)

target_compile_definitions(Radiator PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(Radiator
    PRIVATE
        RadiatorAssets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ---- the new plugins -------------------------------------------------------
add_subdirectory(Toaster)
add_subdirectory(Accordion)
add_subdirectory(FryingPan)
add_subdirectory(Pump)

option(LOVEBOX_BUILD_TESTS "Build the DSP test program" OFF)
if(LOVEBOX_BUILD_TESTS)
    add_subdirectory(Tests)
endif()
