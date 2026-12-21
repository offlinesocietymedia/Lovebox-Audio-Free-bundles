juce_add_binary_data(ToasterData HEADER_NAME "ToasterData.h" NAMESPACE ToasterData SOURCES
    Assets/frame.png Assets/title.png Assets/label_heat.png Assets/dial.png
    Assets/toast_0.png Assets/toast_1.png Assets/toast_2.png Assets/toast_3.png Assets/toast_4.png)

juce_add_plugin(Toaster
    COMPANY_NAME "Lovebox Audio"
    PLUGIN_MANUFACTURER_CODE Lvbx
    PLUGIN_CODE Toas
    FORMATS ${LOVEBOX_FORMATS}
    PRODUCT_NAME "Lovebox Toaster"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Fx Distortion
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(Toaster PRIVATE
    Source/ToasterProcessor.cpp Source/ToasterProcessor.h
    Source/ToasterEditor.cpp Source/ToasterEditor.h)

target_include_directories(Toaster PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../Shared)
target_compile_definitions(Toaster PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(Toaster
    PRIVATE ToasterData juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
