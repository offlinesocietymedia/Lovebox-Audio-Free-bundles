juce_add_binary_data(PumpData HEADER_NAME "PumpData.h" NAMESPACE PumpData SOURCES
    Assets/frame.png Assets/title.png Assets/label_pump.png Assets/label_sync.png Assets/label_audio.png Assets/dial.png
    Assets/pump_0.png Assets/pump_1.png Assets/pump_2.png)

juce_add_plugin(Pump
    COMPANY_NAME "Lovebox Audio"
    PLUGIN_MANUFACTURER_CODE Lvbx
    PLUGIN_CODE Pump
    FORMATS ${LOVEBOX_FORMATS}
    PRODUCT_NAME "Lovebox Pump"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Fx Dynamics
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(Pump PRIVATE
    Source/PumpProcessor.cpp Source/PumpProcessor.h Source/PumpCurves.h
    Source/PumpEditor.cpp Source/PumpEditor.h)

target_include_directories(Pump PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../Shared)
target_compile_definitions(Pump PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(Pump
    PRIVATE PumpData juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
