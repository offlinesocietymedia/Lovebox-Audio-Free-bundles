juce_add_binary_data(AccordionData HEADER_NAME "AccordionData.h" NAMESPACE AccordionData SOURCES
    Assets/frame.png Assets/title.png Assets/label_width.png Assets/label_mono.png Assets/label_wide.png
    Assets/acc_cap.png Assets/acc_body_squeezed.png Assets/acc_body_normal.png Assets/acc_body_wide.png)

juce_add_plugin(Accordion
    COMPANY_NAME "Lovebox Audio"
    PLUGIN_MANUFACTURER_CODE Lvbx
    PLUGIN_CODE Acrd
    FORMATS ${LOVEBOX_FORMATS}
    PRODUCT_NAME "Lovebox Accordion"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Fx Spatial
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(Accordion PRIVATE
    Source/AccordionProcessor.cpp Source/AccordionProcessor.h
    Source/AccordionEditor.cpp Source/AccordionEditor.h)

target_include_directories(Accordion PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../Shared)
target_compile_definitions(Accordion PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(Accordion
    PRIVATE AccordionData juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
