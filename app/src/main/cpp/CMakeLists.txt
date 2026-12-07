cmake_minimum_required(VERSION 3.22.1)
# The version is passed down into Surge XT's version file, so keep it a real number.
project(tinystudio VERSION 0.2.0 LANGUAGES C CXX ASM)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(tinystudio SHARED native-lib.cpp engine.cpp)
target_compile_options(tinystudio PRIVATE -O3 -ffast-math -Wall -frtti -fexceptions)
target_link_libraries(tinystudio aaudio log)

# ------------------------------------------------------------------ Plaits (Mutable Instruments, MIT)
# Vendored in mi/ (plaits/dsp + the bits of stmlib it needs). Only plaitsx.cpp sees these headers.
file(GLOB_RECURSE PLAITS_SRC CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/mi/*.cc)
add_library(plaits STATIC ${PLAITS_SRC})
target_include_directories(plaits PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/mi)
target_compile_options(plaits PRIVATE -O3 -ffast-math -w)
# TEST = stmlib's portable code paths (the default ones are 32-bit ARM Cortex-M assembly)
target_compile_definitions(plaits PRIVATE TEST)
target_sources(tinystudio PRIVATE plaitsx.cpp)
set_source_files_properties(plaitsx.cpp PROPERTIES COMPILE_DEFINITIONS TEST COMPILE_OPTIONS "-w")
target_link_libraries(tinystudio plaits)

# ------------------------------------------------------------------ Surge XT (optional)
# scripts/fetch-surge.sh puts the Surge XT source in <repo>/surge. Without it the app still
# builds, just without the Surge XT engine.
set(SURGE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../../../../surge)
if(EXISTS ${SURGE_DIR}/src/common/SurgeSynthesizer.h)
  message(STATUS "TinyStudio: building with Surge XT from ${SURGE_DIR}")
  set(SURGE_SKIP_JUCE_FOR_RACK TRUE CACHE BOOL "" FORCE)
  set(SURGE_BUILD_TESTRUNNER OFF CACHE BOOL "" FORCE)
  set(SURGE_BUILD_CLAP OFF CACHE BOOL "" FORCE)
  set(SURGE_BUILD_FX OFF CACHE BOOL "" FORCE)
  set(SURGE_BUILD_XT OFF CACHE BOOL "" FORCE)
  set(SURGE_SKIP_STANDALONE TRUE CACHE BOOL "" FORCE)
  set(SURGE_SKIP_ALSA TRUE CACHE BOOL "" FORCE)
  set(SURGE_SKIP_JACK TRUE CACHE BOOL "" FORCE)
  set(SURGE_LUA_IMPL puc CACHE STRING "" FORCE)          # plain C Lua: Formula modulator + wavetable script work
  set(SURGE_SKIP_ODDSOUND_MTS TRUE CACHE BOOL "" FORCE)
  set(SURGE_SKIP_WERROR TRUE CACHE BOOL "" FORCE)
  set(SURGE_SKIP_PIE_CHANGE TRUE CACHE BOOL "" FORCE)
  set(ENABLE_LTO OFF CACHE BOOL "" FORCE)
  if(ANDROID AND NOT TARGET pthread)
    add_library(pthread INTERFACE)   # Surge links "pthread"; on Android threads live in libc
  endif()
  add_subdirectory(${SURGE_DIR} surge EXCLUDE_FROM_ALL)
  target_sources(tinystudio PRIVATE surgext.cpp)
  target_link_libraries(tinystudio surge-common)
  target_compile_definitions(tinystudio PRIVATE TS_WITH_SURGE=1)
else()
  message(STATUS "TinyStudio: Surge XT source not found - building without the Surge XT engine")
endif()
