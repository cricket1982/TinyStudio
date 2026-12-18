# TinyStudio VST3 plugin
# The sound engine is shared with the Android app: it's compiled straight from ../app/src/main/cpp.
#
#   cmake -B build -DCMAKE_BUILD_TYPE=Release
#   cmake --build build --config Release
#
# JUCE 7.0.12 is downloaded automatically, or point JUCE_DIR at a local copy (-DJUCE_DIR=C:/dev/JUCE).
cmake_minimum_required(VERSION 3.22)
project(TinyStudioPlugin VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")   # no VC++ redistributable needed

set(JUCE_DIR "" CACHE PATH "Path to a local JUCE 7 checkout (leave empty to download it)")
if(JUCE_DIR)
  add_subdirectory(${JUCE_DIR} juce)
else()
  include(FetchContent)
  FetchContent_Declare(juce GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 7.0.12 GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(juce)
endif()

set(ENGINE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../app/src/main/cpp)

# ------------------------------------------------------------------ Plaits (Mutable Instruments, MIT)
file(GLOB_RECURSE PLAITS_SRC CONFIGURE_DEPENDS ${ENGINE_DIR}/mi/*.cc)
add_library(ts_plaits STATIC ${PLAITS_SRC})
target_include_directories(ts_plaits PUBLIC ${ENGINE_DIR}/mi)
target_compile_definitions(ts_plaits PRIVATE TEST)
set_target_properties(ts_plaits PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(MSVC)
  target_compile_options(ts_plaits PRIVATE /O2 /fp:fast /w)
else()
  target_compile_options(ts_plaits PRIVATE -O3 -ffast-math -w)
endif()

# ------------------------------------------------------------------ Airwindows (Chris Johnson, MIT): every insert / master / send effect
include(${ENGINE_DIR}/third_party/airwindows/airwindows.cmake)
add_library(ts_airwindows STATIC ${AIRWINDOWS_SOURCES} ${ENGINE_DIR}/awfx/awfx.cpp)
target_include_directories(ts_airwindows PUBLIC ${ENGINE_DIR})
target_compile_definitions(ts_airwindows PRIVATE _USE_MATH_DEFINES)
set_target_properties(ts_airwindows PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(MSVC)
  target_compile_options(ts_airwindows PRIVATE /O2 /w /bigobj)
else()
  target_compile_options(ts_airwindows PRIVATE -O2 -w)
endif()

# ------------------------------------------------------------------ the plugin
juce_add_plugin(TinyStudio
  COMPANY_NAME "cricket1982"
  BUNDLE_ID com.tinystudio.plugin
  PLUGIN_MANUFACTURER_CODE Tnys
  PLUGIN_CODE Tsd1
  FORMATS VST3
  PRODUCT_NAME "TinyStudio"
  IS_SYNTH TRUE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT TRUE
  IS_MIDI_EFFECT FALSE
  EDITOR_WANTS_KEYBOARD_FOCUS TRUE
  VST3_CATEGORIES Instrument Synth Drum
  VST3_AUTO_MANIFEST FALSE
  COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(TinyStudio PRIVATE
  Source/PluginProcessor.cpp
  Source/PluginEditor.cpp
  Source/Defs.cpp
  Source/Pages.cpp
  ${ENGINE_DIR}/engine.cpp
  ${ENGINE_DIR}/plaitsx.cpp)
set_source_files_properties(${ENGINE_DIR}/plaitsx.cpp PROPERTIES COMPILE_DEFINITIONS TEST)
if(MSVC)
  set_source_files_properties(${ENGINE_DIR}/engine.cpp ${ENGINE_DIR}/plaitsx.cpp PROPERTIES COMPILE_OPTIONS "/O2;/fp:fast;/w")
else()
  set_source_files_properties(${ENGINE_DIR}/engine.cpp ${ENGINE_DIR}/plaitsx.cpp PROPERTIES COMPILE_OPTIONS "-O3;-ffast-math;-w")
endif()

target_include_directories(TinyStudio PRIVATE ${ENGINE_DIR} Source)
target_compile_definitions(TinyStudio PUBLIC
  JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
  JUCE_USE_MP3AUDIOFORMAT=1 JUCE_DISPLAY_SPLASH_SCREEN=0
  JUCE_VST3_EMULATE_MIDI_CC_WITH_PARAMETERS=0)
target_link_libraries(TinyStudio PRIVATE ts_plaits ts_airwindows juce::juce_audio_utils juce::juce_audio_formats
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)

if(MINGW)
  # a self-contained .vst3: no MinGW runtime DLLs needed on the PC
  target_link_options(TinyStudio PRIVATE -static -static-libgcc -static-libstdc++)
  target_link_options(TinyStudio_VST3 PRIVATE -static -static-libgcc -static-libstdc++)
endif()

# ------------------------------------------------------------------ tests (cmake -DTS_BUILD_TESTS=ON)
option(TS_BUILD_TESTS "Build the processor test" OFF)
if(TS_BUILD_TESTS)
  juce_add_console_app(TinyStudioTest PRODUCT_NAME "TinyStudioTest")
  target_sources(TinyStudioTest PRIVATE tests/ProcessorTest.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/Defs.cpp Source/Pages.cpp
    ${ENGINE_DIR}/engine.cpp ${ENGINE_DIR}/plaitsx.cpp)
  target_include_directories(TinyStudioTest PRIVATE ${ENGINE_DIR} Source)
  target_compile_definitions(TinyStudioTest PRIVATE JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_USE_MP3AUDIOFORMAT=1)
  target_link_libraries(TinyStudioTest PRIVATE ts_plaits ts_airwindows juce::juce_audio_utils juce::juce_audio_formats juce::juce_recommended_config_flags)
  if(MINGW)
    target_link_options(TinyStudioTest PRIVATE -static -static-libgcc -static-libstdc++)
  endif()
endif()
