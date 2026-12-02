cmake_minimum_required(VERSION 3.22)
project(ElementsPlugin VERSION 0.3.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(APPLE)
  set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
endif()

option(ELEMENTS_BUILD_PLUGIN "Build the AU/VST3 plugin (needs JUCE)" ON)
option(ELEMENTS_BUILD_CHECK  "Build ElementsCheck, the host-less test of the plugin layer and panel (needs JUCE)" OFF)
set(ELEMENTS_JUCE_DIR "" CACHE PATH "Use a local JUCE folder instead of downloading it (optional)")

include(FetchContent)
if(ELEMENTS_JUCE_DIR)
  add_subdirectory(${ELEMENTS_JUCE_DIR} JUCE)
else()
  FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.6
    GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(JUCE)
endif()

# The panel's fonts (built into the plugin so it looks and measures the same on every Mac and in the check).
juce_add_binary_data(ChFonts
  HEADER_NAME AnmFontData.h
  NAMESPACE   AnmFontData
  SOURCES
    fonts/SpaceGrotesk-Regular.ttf
    fonts/SpaceGrotesk-Medium.ttf
    fonts/Marcellus-Regular.ttf)

# --- DSP core: vendored Elements/stmlib code + our JUCE-free wrapper, built with plain flags ---
add_library(elements_core STATIC
  src/ElementsEngine.cpp
  third_party/elements/dsp/exciter.cc
  third_party/elements/dsp/multistage_envelope.cc
  third_party/elements/dsp/ominous_voice.cc
  third_party/elements/dsp/part.cc
  third_party/elements/dsp/resonator.cc
  third_party/elements/dsp/string.cc
  third_party/elements/dsp/tube.cc
  third_party/elements/dsp/voice.cc
  third_party/elements/resources.cc
  third_party/stmlib/utils/random.cc
  third_party/stmlib/dsp/units.cc)
target_include_directories(elements_core PUBLIC src third_party)
target_compile_definitions(elements_core PRIVATE TEST=1)
set_target_properties(elements_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
# Some upstream headers rely on <cstdio>/<cstdlib>/<cmath>/<cstdint> being pulled in transitively.
if(MSVC)
  target_compile_options(elements_core PRIVATE /FIcstdio /FIcstdlib /FIcmath /FIcstdint)
else()
  target_compile_options(elements_core PRIVATE "SHELL:-include cstdio" "SHELL:-include cstdlib" "SHELL:-include cmath" "SHELL:-include cstdint" -Wno-unused-local-typedef)
endif()

# --- Headless test of the DSP wrapper:  cmake --build build --target engine_test && build/engine_test ---
add_executable(engine_test EXCLUDE_FROM_ALL src/engine_test.cpp)
target_link_libraries(engine_test PRIVATE elements_core)

# --- Model-switching regression test:  JUNK=0xFF build/sweep_test ---
add_executable(sweep_test EXCLUDE_FROM_ALL src/sweep_test.cpp)
target_link_libraries(sweep_test PRIVATE elements_core)

# --- Pitch Snap test (function, string-model pitch, same sound as Off at the snapped value, all models; JUCE-free):
#     cmake --build build --target pitch_snap_test && build/pitch_snap_test ---
add_executable(pitch_snap_test EXCLUDE_FROM_ALL src/pitch_snap_test.cpp)
target_link_libraries(pitch_snap_test PRIVATE elements_core)



if(ELEMENTS_BUILD_PLUGIN)
# Plugin formats: AU + VST3 (+ Standalone for quick testing).
set(FORMATS VST3 Standalone)
if(APPLE)
  list(APPEND FORMATS AU)
endif()

juce_add_plugin(Elements
  COMPANY_NAME "particledots"
  PLUGIN_MANUFACTURER_CODE Ptdt
  PLUGIN_CODE Elem
  FORMATS ${FORMATS}
  PRODUCT_NAME "Chladni"
  IS_SYNTH FALSE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT FALSE
  AU_MAIN_TYPE kAudioUnitType_MusicEffect   # lets Logic route MIDI to it as a "MIDI-controlled effect"
  COPY_PLUGIN_AFTER_BUILD TRUE)

# --- The plugin ---
target_sources(Elements PRIVATE src/PluginProcessor.cpp src/PluginEditor.cpp src/Controls.cpp)
target_compile_definitions(Elements PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(Elements PRIVATE
  elements_core
  ChFonts
  juce::juce_audio_utils
  juce::juce_recommended_config_flags
  juce::juce_recommended_warning_flags)

# --- Processor-level test (the real parameters -> engine wiring, state; no host or window):  build/plugin_test ---
add_executable(plugin_test EXCLUDE_FROM_ALL src/plugin_test.cpp)
target_compile_definitions(plugin_test PRIVATE JucePlugin_Name="Chladni" JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(plugin_test PRIVATE Elements juce::juce_audio_utils juce::juce_recommended_config_flags)
endif()

# --- ElementsCheck: the plugin layer and the panel without a host (controls, saved projects, the panel and its pictures,
#     drawing cost). Not part of the plugin; the build workflow runs it on every push. ---
if(ELEMENTS_BUILD_CHECK)
juce_add_console_app(ElementsCheck PRODUCT_NAME "ElementsCheck")
set_target_properties(ElementsCheck PROPERTIES EXCLUDE_FROM_ALL TRUE)
target_sources(ElementsCheck PRIVATE
  check/Check.cpp
  src/PluginProcessor.cpp
  src/PluginEditor.cpp
  src/Controls.cpp)
target_include_directories(ElementsCheck PRIVATE src check)
target_compile_definitions(ElementsCheck PRIVATE
  JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_ALSA=0 JUCE_JACK=0 JUCE_MODAL_LOOPS_PERMITTED=0
  ELEMENTS_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/check/golden"
  JucePlugin_Name="Chladni")
target_link_libraries(ElementsCheck
  PRIVATE
    elements_core
    ChFonts
    juce::juce_audio_processors
    juce::juce_gui_basics
  PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)
endif()
