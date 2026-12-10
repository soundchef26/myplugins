cmake_minimum_required(VERSION 3.22)

# Muss VOR project() stehen: Universal Binary (Apple Silicon + Intel), 64 Bit
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")

project(VocalRiderPlus VERSION 1.0.0)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW ON)
FetchContent_MakeAvailable(JUCE)

option(VR_INSTALL_AFTER_BUILD "Plugin nach dem Build in ~/Library/Audio/Plug-Ins kopieren" OFF)

juce_add_plugin(VocalRiderPlus
    COMPANY_NAME "casa occidente"
    BUNDLE_ID com.casaoccidente.VocalRiderPlus
    PLUGIN_MANUFACTURER_CODE Dieg
    PLUGIN_CODE Vrp1
    FORMATS VST3 AU
    PRODUCT_NAME "VocalRider Plus"
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Dynamics
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD ${VR_INSTALL_AFTER_BUILD})

target_sources(VocalRiderPlus PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(VocalRiderPlus PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(VocalRiderPlus
    PRIVATE juce::juce_audio_utils juce::juce_dsp
    PUBLIC  juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
