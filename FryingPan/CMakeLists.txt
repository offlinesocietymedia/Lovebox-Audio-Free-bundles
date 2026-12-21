juce_add_binary_data(FryingPanData HEADER_NAME "FryingPanData.h" NAMESPACE FryingPanData SOURCES
    Assets/frame.png Assets/title.png Assets/label_sizzle.png Assets/label_listen.png Assets/dial.png
    Assets/pan_0.png Assets/pan_1.png Assets/pan_2.png Assets/pan_3.png Assets/pan_4.png)

juce_add_plugin(FryingPan
    COMPANY_NAME "Lovebox Audio"
    PLUGIN_MANUFACTURER_CODE Lvbx
    PLUGIN_CODE Fpan
    FORMATS ${LOVEBOX_FORMATS}
    PRODUCT_NAME "Lovebox Frying Pan"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Fx
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(FryingPan PRIVATE
    Source/FryingPanProcessor.cpp Source/FryingPanProcessor.h
    Source/FryingPanEditor.cpp Source/FryingPanEditor.h)

target_include_directories(FryingPan PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../Shared)
target_compile_definitions(FryingPan PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(FryingPan
    PRIVATE FryingPanData juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
