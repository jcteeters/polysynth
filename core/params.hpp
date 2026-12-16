#pragma once

#include <array>
#include <cstddef>
#include <string_view>

namespace polysynth {

/// Every user-facing setting. The JUCE parameter layout and the web
/// sliders are both built from `kParamSpecs`, so ranges and defaults are
/// defined once.
enum class ParamId : int {
  Waveform,   // 0 sine, 1 saw, 2 square, 3 triangle
  Attack,     // seconds, full-scale
  Decay,      // seconds, full-scale
  Sustain,    // level 0-1
  Release,    // seconds, full-scale
  Cutoff,     // Hz
  Resonance,  // 0-1 (Q 0.5-20)
  Gain,       // master gain, dB
  Voices,     // polyphony limit
  Count
};

inline constexpr std::size_t kParamCount = static_cast<std::size_t>(ParamId::Count);

struct ParamSpec {
  std::string_view id;    // stable identifier (JUCE parameter ID, web key)
  std::string_view name;  // label for the UI
  std::string_view unit;
  float min;
  float max;
  float defaultValue;
  bool integer;           // rounded to whole numbers
  bool logScale;          // sliders should move on a log scale
};

inline constexpr std::array<ParamSpec, kParamCount> kParamSpecs{{
    {"waveform", "Waveform", "", 0.0f, 3.0f, 1.0f, true, false},
    {"attack", "Attack", "s", 0.001f, 2.0f, 0.005f, false, true},
    {"decay", "Decay", "s", 0.001f, 4.0f, 0.3f, false, true},
    {"sustain", "Sustain", "", 0.0f, 1.0f, 0.7f, false, false},
    {"release", "Release", "s", 0.001f, 5.0f, 0.4f, false, true},
    {"cutoff", "Cutoff", "Hz", 20.0f, 20000.0f, 4000.0f, false, true},
    {"resonance", "Resonance", "", 0.0f, 1.0f, 0.15f, false, false},
    {"gain", "Gain", "dB", -60.0f, 0.0f, -9.0f, false, false},
    {"voices", "Voices", "", 1.0f, 16.0f, 16.0f, true, false},
}};

[[nodiscard]] constexpr const ParamSpec& spec(ParamId id) { return kParamSpecs[static_cast<std::size_t>(id)]; }

}  // namespace polysynth
