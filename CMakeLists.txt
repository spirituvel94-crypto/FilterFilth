cmake_minimum_required(VERSION 3.22)
project(FilterFilth VERSION 1.0.0)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)
juce_add_plugin(FilterFilth
  PRODUCT_NAME "Filter Filth" COMPANY_NAME "FilthAudio"
  PLUGIN_MANUFACTURER_CODE Flth PLUGIN_CODE Ffth
  IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE VST3_CATEGORIES Fx Filter FORMATS VST3 Standalone)
target_sources(FilterFilth PRIVATE Source/Plugin.cpp)
target_compile_definitions(FilterFilth PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(FilterFilth PRIVATE juce::juce_audio_utils PUBLIC juce::juce_recommended_config_flags)
