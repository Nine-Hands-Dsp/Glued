# Outil hors plugin : compile le processeur + la fenetre de Glued sous Linux, exporte des captures PNG et mesure le DSP
cmake_minimum_required(VERSION 3.22)
project(GluedRender VERSION 1.0.0)
set(CMAKE_CXX_STANDARD 17)
add_subdirectory(${JUCE_DIR} JUCE)
set(W ${CMAKE_CURRENT_SOURCE_DIR}/../..)
file(STRINGS ${W}/CMakeLists.txt CM_PRJ REGEX "^project\\(Glued VERSION")
string(REGEX MATCH "[0-9]+\\.[0-9]+\\.[0-9]+" CM_VER "${CM_PRJ}")
file(GLOB GLUED_ART ${W}/assets/*.png)
juce_add_binary_data(GluedAssets SOURCES ${GLUED_ART}
  ${W}/fonts/Orbitron-Medium.ttf ${W}/fonts/Orbitron-Bold.ttf
  ${W}/fonts/Poppins-Regular.ttf ${W}/fonts/Poppins-Medium.ttf ${W}/fonts/Poppins-Bold.ttf)
juce_add_console_app(GluedRender PRODUCT_NAME "GluedRender")
target_sources(GluedRender PRIVATE main.cpp ${W}/PluginProcessor.cpp ${W}/PluginEditor.cpp ${W}/WindowMinSize.cpp)
target_include_directories(GluedRender PRIVATE ${W})
target_compile_definitions(GluedRender PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_ALSA=0 JUCE_JACK=0
  JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0 JUCE_USE_XSHM=0 JucePlugin_Name="Glued" JucePlugin_VersionString="${CM_VER}"
  JucePlugin_Build_VST3=0 JUCE_STANDALONE_APPLICATION=1 JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(GluedRender PRIVATE GluedAssets juce::juce_audio_utils juce::juce_recommended_config_flags)
