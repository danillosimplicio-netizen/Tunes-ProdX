cmake_minimum_required(VERSION 3.22)
project(TunesProdXAutoTune VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

include(FetchContent)
FetchContent_Declare(JUCE
  GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
  GIT_TAG 8.0.6
  GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(TunesProdXAutoTune
  COMPANY_NAME "Tunes ProdX"
  BUNDLE_ID "com.tunesprodx.autotune"
  PLUGIN_MANUFACTURER_CODE TPrX
  PLUGIN_CODE TpAt
  FORMATS VST3
  PRODUCT_NAME "Tunes-ProdX AutoTune"
  DESCRIPTION "Real-time vocal pitch correction"
  IS_SYNTH FALSE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT FALSE
  IS_MIDI_EFFECT FALSE
  EDITOR_WANTS_KEYBOARD_FOCUS FALSE
  COPY_PLUGIN_AFTER_BUILD TRUE
  VST3_CATEGORIES Fx Pitch)

juce_generate_juce_header(TunesProdXAutoTune)

target_sources(TunesProdXAutoTune PRIVATE
  Source/PluginProcessor.cpp
  Source/PluginProcessor.h)

target_compile_definitions(TunesProdXAutoTune PUBLIC
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(TunesProdXAutoTune PRIVATE
  juce::juce_audio_utils
  juce::juce_dsp
  PUBLIC
  juce::juce_recommended_config_flags
  juce::juce_recommended_lto_flags
  juce::juce_recommended_warning_flags)
