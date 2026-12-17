# SPDX-License-Identifier: AGPL-3.0-or-later
# TommyLeslie - an effect, VST3 for Windows 11. Build: pwsh -File ..\..\common\build.ps1 effects\TommyLeslie
cmake_minimum_required(VERSION 3.25)
project(TommyLeslie VERSION 0.1.0 LANGUAGES C CXX RC)
include(../../common/cmake/TommyInstrument.cmake) # JUCE, the compiler's options; the shell itself is for instruments

add_library(rotor STATIC engine/whirl.c engine/eqcomp.c engine/host.c)
tommy_engine_options(rotor)
target_include_directories(rotor PUBLIC engine)

juce_add_binary_data(TommyAssets SOURCES "${TOMMY_COMMON}/assets/fonts/Inter-Regular.ttf"
  "${TOMMY_COMMON}/assets/fonts/Inter-Medium.ttf" "${TOMMY_COMMON}/assets/fonts/Inter-SemiBold.ttf")
juce_add_plugin(TommyLeslie PRODUCT_NAME "TommyLeslie" COMPANY_NAME "Aweussom" BUNDLE_ID "com.aweussom.TommyLeslie"
  PLUGIN_MANUFACTURER_CODE Awsm PLUGIN_CODE TmLs FORMATS VST3 VST3_CATEGORIES Fx Modulation
  IS_SYNTH FALSE NEEDS_MIDI_INPUT TRUE NEEDS_MIDI_OUTPUT FALSE IS_MIDI_EFFECT FALSE EDITOR_WANTS_KEYBOARD_FOCUS FALSE COPY_PLUGIN_AFTER_BUILD FALSE)

add_library(Effect INTERFACE)
target_sources(Effect INTERFACE source/PluginProcessor.cpp source/PluginEditor.cpp "${TOMMY_COMMON}/source/LookAndFeel.cpp")
target_include_directories(Effect INTERFACE source "${TOMMY_COMMON}/source")
target_compile_options(Effect INTERFACE /utf-8 /Zc:__cplusplus /Zc:preprocessor /bigobj /arch:AVX2)
target_compile_definitions(Effect INTERFACE _USE_MATH_DEFINES NOMINMAX JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(Effect INTERFACE rotor TommyAssets juce::juce_audio_utils juce::juce_audio_processors juce::juce_gui_basics
  juce::juce_recommended_config_flags)
target_link_libraries(TommyLeslie PRIVATE Effect)

include(FetchContent)
FetchContent_Declare(Catch2 GIT_REPOSITORY https://github.com/catchorg/Catch2.git GIT_TAG v3.8.1 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(Catch2)
add_executable(Tests tests/LeslieTests.cpp "${TOMMY_COMMON}/tests/Main.cpp")
target_link_libraries(Tests PRIVATE Effect Catch2::Catch2)
target_compile_definitions(Tests PRIVATE JucePlugin_Name="TommyLeslie" JUCE_STANDALONE_APPLICATION=0 JUCE_MODAL_LOOPS_PERMITTED=1)
