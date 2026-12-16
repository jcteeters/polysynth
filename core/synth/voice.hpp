#pragma once

#include <cstdint>

#include "synth/adsr.hpp"
#include "synth/oscillator.hpp"
#include "synth/svf.hpp"

namespace polysynth {

/// Settings shared by every voice, read once per block.
struct VoiceParams {
  Waveform waveform = Waveform::Saw;
  AdsrSettings envelope;
  float cutoffHz = 8000.0f;
  float resonance = 0.1f;  // 0 to 1
};

/// One note: oscillator -> low-pass filter -> envelope, scaled by velocity.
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

  [[nodiscard]] bool active() const { return envelope_.active(); }
  [[nodiscard]] bool held() const { return active() && envelope_.stage() != Adsr::Stage::Release; }
  [[nodiscard]] int note() const { return note_; }
  [[nodiscard]] float level() const { return envelope_.level(); }
  [[nodiscard]] std::uint64_t startOrder() const { return startOrder_; }

 private:
  double sampleRate_ = 48000.0;
  Oscillator oscillator_;
  Svf filter_;
  Adsr envelope_;
  int note_ = -1;
  float velocity_ = 0.0f;
  std::uint64_t startOrder_ = 0;
};

/// Equal-temperament frequency of a MIDI note (A4 = 69 = 440 Hz).
double midiToHz(double note);

}  // namespace polysynth
