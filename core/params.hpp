#pragma once

#include <array>
#include <cstddef>
#include <string_view>

namespace polysynth {

/// Oscillator slots per voice. A patch turns slots on and off; the first
/// starts on, as a plain saw.
inline constexpr int kOscillators = 4;

/// The settings of one oscillator slot, in table order.
enum class OscField : int {
  On,      // 0 off, 1 on
  Wave,    // 0 sine, 1 saw, 2 square, 3 triangle
  Octave,  // -2 to +2
  Detune,  // cents
  Level,   // 0-1
  Count
};

inline constexpr int kOscFields = static_cast<int>(OscField::Count);

/// Every user-facing setting, laid out like a classic polysynth:
/// oscillators -> mixer -> low-pass filter (with its own envelope) ->
/// amplifier envelope -> master. The JUCE parameter layout and the web
/// controls are both built from `kParamSpecs`, so ranges and defaults are
/// defined once.
enum class ParamId : int {
  // The oscillator slots come first, kOscFields each: see oscParam().
  Cutoff = kOscillators * kOscFields,  // Hz
  Resonance,                           // 0-1 (Q 0.5-20)
  EnvAmount,                           // octaves the filter envelope moves the cutoff, +/-
  FilterAttack,                        // seconds, full-scale
  FilterDecay,
  FilterSustain,  // level 0-1
  FilterRelease,
  AmpAttack,  // seconds, full-scale
  AmpDecay,
  AmpSustain,  // level 0-1
  AmpRelease,
  Gain,    // master volume, dB
  Voices,  // polyphony limit
  Count
};

/// The parameter for one field of oscillator slot `slot` (0-based).
[[nodiscard]] constexpr ParamId oscParam(int slot, OscField field) {
  return static_cast<ParamId>(slot * kOscFields + static_cast<int>(field));
}

inline constexpr std::size_t kParamCount = static_cast<std::size_t>(ParamId::Count);

struct ParamSpec {
  std::string_view id;    // stable identifier (JUCE parameter ID, web key)
  std::string_view name;  // label for the UI
  std::string_view unit;
  float min;
  float max;
  float defaultValue;
  bool integer;           // rounded to whole numbers
  bool logScale;          // controls should move on a log scale
};

// The default patch is one unfiltered saw with an organ-like envelope: on
// while the key is held, with just enough attack and release not to click.
// The volume leaves room for a four-note chord before the soft clip.
inline constexpr std::array<ParamSpec, kParamCount> kParamSpecs{{
    {"osc1_on", "Osc 1 On", "", 0.0f, 1.0f, 1.0f, true, false},
    {"osc1_wave", "Osc 1 Wave", "", 0.0f, 3.0f, 1.0f, true, false},
    {"osc1_octave", "Osc 1 Octave", "oct", -2.0f, 2.0f, 0.0f, true, false},
    {"osc1_detune", "Osc 1 Detune", "cents", -50.0f, 50.0f, 0.0f, false, false},
    {"osc1_level", "Osc 1 Level", "", 0.0f, 1.0f, 1.0f, false, false},
    {"osc2_on", "Osc 2 On", "", 0.0f, 1.0f, 0.0f, true, false},
    {"osc2_wave", "Osc 2 Wave", "", 0.0f, 3.0f, 1.0f, true, false},
    {"osc2_octave", "Osc 2 Octave", "oct", -2.0f, 2.0f, 0.0f, true, false},
    {"osc2_detune", "Osc 2 Detune", "cents", -50.0f, 50.0f, 0.0f, false, false},
    {"osc2_level", "Osc 2 Level", "", 0.0f, 1.0f, 1.0f, false, false},
    {"osc3_on", "Osc 3 On", "", 0.0f, 1.0f, 0.0f, true, false},
    {"osc3_wave", "Osc 3 Wave", "", 0.0f, 3.0f, 1.0f, true, false},
    {"osc3_octave", "Osc 3 Octave", "oct", -2.0f, 2.0f, 0.0f, true, false},
    {"osc3_detune", "Osc 3 Detune", "cents", -50.0f, 50.0f, 0.0f, false, false},
    {"osc3_level", "Osc 3 Level", "", 0.0f, 1.0f, 1.0f, false, false},
    {"osc4_on", "Osc 4 On", "", 0.0f, 1.0f, 0.0f, true, false},
    {"osc4_wave", "Osc 4 Wave", "", 0.0f, 3.0f, 1.0f, true, false},
    {"osc4_octave", "Osc 4 Octave", "oct", -2.0f, 2.0f, 0.0f, true, false},
    {"osc4_detune", "Osc 4 Detune", "cents", -50.0f, 50.0f, 0.0f, false, false},
    {"osc4_level", "Osc 4 Level", "", 0.0f, 1.0f, 1.0f, false, false},
    {"cutoff", "Cutoff", "Hz", 20.0f, 20000.0f, 20000.0f, false, true},
    {"resonance", "Resonance", "", 0.0f, 1.0f, 0.0f, false, false},
    {"env_amount", "Env Amount", "oct", -6.0f, 6.0f, 0.0f, false, false},
    {"filter_attack", "Filter Attack", "s", 0.001f, 2.0f, 0.005f, false, true},
    {"filter_decay", "Filter Decay", "s", 0.001f, 4.0f, 0.3f, false, true},
    {"filter_sustain", "Filter Sustain", "", 0.0f, 1.0f, 0.0f, false, false},
    {"filter_release", "Filter Release", "s", 0.001f, 5.0f, 0.3f, false, true},
    {"amp_attack", "Amp Attack", "s", 0.001f, 2.0f, 0.002f, false, true},
    {"amp_decay", "Amp Decay", "s", 0.001f, 4.0f, 0.3f, false, true},
    {"amp_sustain", "Amp Sustain", "", 0.0f, 1.0f, 1.0f, false, false},
    {"amp_release", "Amp Release", "s", 0.001f, 5.0f, 0.05f, false, true},
    {"gain", "Volume", "dB", -60.0f, 0.0f, -12.0f, false, false},
    {"voices", "Voices", "", 1.0f, 16.0f, 16.0f, true, false},
}};

[[nodiscard]] constexpr const ParamSpec& spec(ParamId id) { return kParamSpecs[static_cast<std::size_t>(id)]; }

}  // namespace polysynth
