cmake_minimum_required(VERSION 3.22)
project(polysynth VERSION 0.1.0 LANGUAGES C CXX)

# One C++20 DSP core (core/), wrapped twice: a JUCE app and plugin
# (juce_app/) and a WebAssembly module for the browser (web/).

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(POLYSYNTH_TESTS "Build the core unit tests" ON)
option(POLYSYNTH_JUCE "Build the JUCE app and plugins" OFF)

# The MinGW build of CMake on Windows has no CA bundle of its own; borrow
# Git's so FetchContent downloads stay verified. Official CMake builds don't
# need this, and it's skipped when the file isn't there.
if(WIN32 AND NOT CMAKE_TLS_CAINFO)
  file(TO_CMAKE_PATH "$ENV{ProgramFiles}" program_files)
  foreach(bundle "${program_files}/Git/ucrt64/etc/ssl/certs/ca-bundle.crt"
                 "${program_files}/Git/mingw64/etc/ssl/certs/ca-bundle.crt")
    if(EXISTS "${bundle}")
      set(CMAKE_TLS_CAINFO "${bundle}")
      break()
    endif()
  endforeach()
endif()

include(FetchContent)
enable_testing()

add_subdirectory(core)

if(EMSCRIPTEN)
  add_subdirectory(web)
elseif(POLYSYNTH_JUCE)
  add_subdirectory(juce_app)
endif()
