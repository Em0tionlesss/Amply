cmake_minimum_required(VERSION 3.22)
project(AmpRig VERSION 0.1.0)
set(CMAKE_CXX_STANDARD 17)

include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(AmpRig
    PRODUCT_NAME "AmpRig"
    COMPANY_NAME "MyAudio"
    PLUGIN_MANUFACTURER_CODE Myau
    PLUGIN_CODE Arig
    FORMATS VST3 Standalone
    MICROPHONE_PERMISSION_ENABLED TRUE)

target_sources(AmpRig PRIVATE Source/Plugin.cpp)
target_compile_definitions(AmpRig PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(AmpRig
    PRIVATE juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)
