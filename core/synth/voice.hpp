#pragma once

#include <array>
#include <cstdint>

#include "params.hpp"
#include "synth/adsr.hpp"
#include "synth/oscillator.hpp"
#include "synth/svf.hpp"

namespace polysynth {

/// One oscillator slot of the patch.
struct OscSettings {
  bool on = false;
  Waveform waveform = Waveform::Saw;
  float ratio = 1.0f;  // frequency relative to the note (octave and detune)
  float level = 1.0f;
};

/// Settings shared by every voice, read once per block.
struct VoiceParams {
  std::array<OscSettings, kOscillators> oscillators{{{true}}};
  float cutoffHz = 20000.0f;
  float resonance = 0.0f;   // 0 to 1
  float envOctaves = 0.0f;  // how far the filter envelope at full level moves the cutoff
  AdsrSettings filterEnvelope;
  AdsrSettings ampEnvelope;
};

/// One note, wired like a classic polysynth voice: the oscillators are
/// mixed into a low-pass filter whose cutoff its own envelope can sweep,
/// then the amplifier envelope, scaled by velocity.
class Voice {
 public:
  void prepare(double sampleRate);

  /// Starts `note` (MIDI number). `startOrder` increases with every note
  /// started, so the voice manager can tell which voice is oldest.
  void start(int note, float velocity, std::uint64_t startOrder);
  void release();
  void stop();  // silent immediately

  /// Adds `n` samples of this voice into `out`.
  void render(float* out, int n, const VoiceParams& params);

  [[nodiscard]] bool active() const { return amp_.active(); }
  [[nodiscard]] bool held() const { return active() && amp_.stage() != Adsr::Stage::Release; }
  [[nodiscard]] int note() const { return note_; }
  [[nodiscard]] float level() const { return amp_.level(); }
  [[nodiscard]] std::uint64_t startOrder() const { return startOrder_; }

 private:
  double sampleRate_ = 48000.0;
  std::array<Oscillator, kOscillators> oscillators_;
  Svf filter_;
  Adsr filterEnvelope_;
  Adsr amp_;
  double noteHz_ = 440.0;
  int note_ = -1;
  float velocity_ = 0.0f;
  std::uint64_t startOrder_ = 0;
};

/// Equal-temperament frequency of a MIDI note (A4 = 69 = 440 Hz).
double midiToHz(double note);

}  // namespace polysynth
