cmake_minimum_required(VERSION 3.22)
set(CMAKE_OSX_DEPLOYMENT_TARGET "13.0" CACHE STRING "")
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
project(QueenMonarca VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

set(JUCE_DIR "" CACHE PATH "Local JUCE checkout; downloaded when empty")
if(JUCE_DIR)
  add_subdirectory(${JUCE_DIR} JUCE EXCLUDE_FROM_ALL)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 9.0.7 GIT_SHALLOW ON)
  FetchContent_MakeAvailable(JUCE)
endif()

set(QM_FORMATS VST3 Standalone)
if(APPLE)
  list(APPEND QM_FORMATS AU)
endif()

juce_add_plugin(QueenMonarca
  PRODUCT_NAME "QUEEN MONARCA"
  COMPANY_NAME "Queen Monarca"
  BUNDLE_ID com.queenmonarca.compressor
  PLUGIN_MANUFACTURER_CODE Qmon
  PLUGIN_CODE Qmc1
  FORMATS ${QM_FORMATS}
  IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE
  VST3_CATEGORIES Fx Dynamics
  AU_MAIN_TYPE kAudioUnitType_Effect
  MICROPHONE_PERMISSION_ENABLED TRUE
  MICROPHONE_PERMISSION_TEXT "QUEEN MONARCA processes sound from your audio input."
  COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(QueenMonarca PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_include_directories(QueenMonarca PUBLIC Source)
target_compile_definitions(QueenMonarca PUBLIC
  JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_REPORT_APP_USAGE=0)
juce_add_binary_data(QMAssets SOURCES
  Assets/Cinzel_600SemiBold.ttf Assets/BarlowSemiCondensed_500Medium.ttf Assets/BarlowSemiCondensed_600SemiBold.ttf)
set_target_properties(QMAssets PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_link_libraries(QueenMonarca
  PRIVATE QMAssets juce::juce_audio_utils juce::juce_dsp
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

option(QM_TESTS "Build the test program" OFF)
if(QM_TESTS)
  juce_add_console_app(QMTests PRODUCT_NAME "QMTests")
  target_sources(QMTests PRIVATE Tests/Tests.cpp)
  target_link_libraries(QMTests PRIVATE QueenMonarca)
  target_include_directories(QMTests PRIVATE $<TARGET_PROPERTY:QueenMonarca,INCLUDE_DIRECTORIES>)
  target_compile_definitions(QMTests PRIVATE $<TARGET_PROPERTY:QueenMonarca,COMPILE_DEFINITIONS>)
endif()
