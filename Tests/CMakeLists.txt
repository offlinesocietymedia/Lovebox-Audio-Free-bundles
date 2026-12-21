juce_add_console_app(LoveboxTest PRODUCT_NAME "LoveboxTest")
target_sources(LoveboxTest PRIVATE LoveboxTest.cpp
    ../Toaster/Source/ToasterProcessor.cpp ../Toaster/Source/ToasterEditor.cpp
    ../Accordion/Source/AccordionProcessor.cpp ../Accordion/Source/AccordionEditor.cpp
    ../FryingPan/Source/FryingPanProcessor.cpp ../FryingPan/Source/FryingPanEditor.cpp
    ../Pump/Source/PumpProcessor.cpp ../Pump/Source/PumpEditor.cpp)
target_include_directories(LoveboxTest PRIVATE ../Shared ../Toaster/Source ../Accordion/Source ../FryingPan/Source ../Pump/Source)
target_compile_definitions(LoveboxTest PRIVATE LOVEBOX_DSP_TEST=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
    JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(LoveboxTest PRIVATE ToasterData AccordionData FryingPanData PumpData
    juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
