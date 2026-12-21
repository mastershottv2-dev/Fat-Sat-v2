cmake_minimum_required(VERSION 3.22)
project(FatSatJuce VERSION 0.1.0)

# JUCE location: explicit cache var > third_party/juce > FetchContent.
set(FATSAT_JUCE_DIR "" CACHE PATH "Path to a JUCE checkout (defaults to third_party/juce or FetchContent)")
if(FATSAT_JUCE_DIR)
  add_subdirectory("${FATSAT_JUCE_DIR}" "${CMAKE_BINARY_DIR}/juce" EXCLUDE_FROM_ALL)
elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/juce/CMakeLists.txt")
  add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/third_party/juce" "${CMAKE_BINARY_DIR}/juce" EXCLUDE_FROM_ALL)
else()
  include(FetchContent)
  FetchContent_Declare(juce
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 9.0.7
    GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(juce)
endif()

juce_add_plugin(FatSat
  PRODUCT_NAME "FatSat"
  COMPANY_NAME "FAT//SAT"
  BUNDLE_ID "com.fatsat.vst3"
  PLUGIN_MANUFACTURER_CODE Ftsa
  PLUGIN_CODE Fts3
  FORMATS VST3
  IS_SYNTH FALSE
  NEEDS_MIDI_INPUT FALSE
  NEEDS_MIDI_OUTPUT FALSE
  IS_MIDI_EFFECT FALSE
  COPY_PLUGIN_AFTER_BUILD FALSE
  VST3_CATEGORIES Fx Dynamics Distortion
)

target_sources(FatSat PRIVATE
  Source/FatSatProcessor.cpp
  Source/FatSatProcessor.h
  Source/FatSatEditor.cpp
  Source/FatSatEditor.h
  Source/SkinKnob.h
  Source/Params.h
  Source/SkinLayout.h
)

juce_add_binary_data(FatSatAssets
  NAMESPACE BinaryData
  SOURCES
    Resources/Inter-ExtraBold.ttf
    Resources/bg_off.png
    Resources/bg_on.png
    Resources/bg_legacy.png
    Resources/bg_legacy_on.png
    Resources/btn_legacy_off.png
    Resources/btn_legacy_on.png
)

target_compile_features(FatSat PRIVATE cxx_std_17)

target_compile_definitions(FatSat PUBLIC
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  JUCE_VST3_CAN_REPLACE_VST2=0
  JUCE_DISPLAY_SPLASH_SCREEN=0
)

target_link_libraries(FatSat
  PRIVATE
    FatSatAssets
    juce::juce_audio_processors
    juce::juce_audio_utils
    juce::juce_gui_extra
  PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)
