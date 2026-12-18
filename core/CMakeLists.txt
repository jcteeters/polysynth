# The DSP core: synth, analysis and oscilloscope helpers. Plain C++20 with
# no JUCE, platform or library dependencies. Nothing on the audio path
# allocates, locks or does I/O.

add_library(polysynth_core STATIC
  analysis/analyzer.cpp
  analysis/chords.cpp
  analysis/fft.cpp
  analysis/notes.cpp
  analysis/peaks.cpp
  analysis/pitch.cpp
  analysis/smoothing.cpp
  analysis/spectrum.cpp
  synth/adsr.cpp
  synth/lfo.cpp
  synth/oscillator.cpp
  synth/svf.cpp
  synth/voice.cpp
  synth/voice_manager.cpp
  scope/scope.cpp
  detector.cpp
  engine.cpp
)
target_include_directories(polysynth_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(polysynth_core PUBLIC cxx_std_20)
if(MSVC)
  target_compile_options(polysynth_core PRIVATE /W4 /permissive-)
else()
  target_compile_options(polysynth_core PRIVATE -Wall -Wextra -Wpedantic -Wshadow)
endif()

if(POLYSYNTH_TESTS AND NOT EMSCRIPTEN)
  add_subdirectory(tests)
endif()
