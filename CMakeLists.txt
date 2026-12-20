cmake_minimum_required(VERSION 3.22)

# macOS : binaire universel (Apple Silicon + Intel), macOS 10.13 minimum (avant project())
if(APPLE)
  set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
  set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "" FORCE)
endif()

project(Glued VERSION 1.0.0)

include(FetchContent)
# JUCE : dossier JUCE/ local s'il existe, sinon archive officielle
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt AND NOT FETCHCONTENT_SOURCE_DIR_JUCE)
  set(FETCHCONTENT_SOURCE_DIR_JUCE ${CMAKE_CURRENT_SOURCE_DIR}/JUCE)
endif()
FetchContent_Declare(JUCE
  URL https://github.com/juce-framework/JUCE/archive/refs/tags/8.0.15.zip
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_MakeAvailable(JUCE)

# calques de la façade (tools/make_art.py)
file(GLOB GLUED_ART CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/assets/*.png)
juce_add_binary_data(GluedAssets SOURCES
  ${GLUED_ART}
  fonts/Orbitron-Medium.ttf fonts/Orbitron-Bold.ttf
  fonts/Poppins-Regular.ttf fonts/Poppins-Medium.ttf fonts/Poppins-Bold.ttf)

juce_add_plugin(Glued
  COMPANY_NAME "NINE HANDS | DSP"
  PLUGIN_MANUFACTURER_CODE Wiga
  PLUGIN_CODE WgGl
  FORMATS VST3
  VST3_CATEGORIES Fx Dynamics
  IS_SYNTH FALSE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT FALSE
  PRODUCT_NAME "Glued"
  BUNDLE_ID "com.ninehandsdsp.glued"
  COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(Glued PRIVATE PluginProcessor.cpp PluginEditor.cpp)

# verrou de taille de la fenetre du DAW (jamais sous 60 %, jamais au-dela de 150 %)
if(APPLE)
  target_sources(Glued PRIVATE WindowMinSize.mm)
  target_link_libraries(Glued PRIVATE "-framework Cocoa")
else()
  target_sources(Glued PRIVATE WindowMinSize.cpp)
endif()
if(WIN32)
  target_link_libraries(Glued PRIVATE comctl32 user32)
endif()

target_compile_definitions(Glued PUBLIC
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  JUCE_VST3_CAN_REPLACE_VST2=0
  JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(Glued
  PRIVATE
    GluedAssets
    juce::juce_audio_utils
  PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)
