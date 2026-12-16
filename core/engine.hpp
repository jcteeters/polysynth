#pragma once

#include <array>

#include "params.hpp"
#include "synth/voice_manager.hpp"

namespace polysynth {

/// The public API of the core: the only header the JUCE app and the
/// WebAssembly module include.
///
/// Real-time safe: after construction nothing allocates, locks or does I/O.
/// Call everything from the audio thread (or with the audio stopped).
class Engine {
 public:
  explicit Engine(double sampleRate = 48000.0);

  /// Sets the sample rate and silences every voice.
  void prepare(double sampleRate);

  void noteOn(int note, float velocity = 1.0f);
  void noteOff(int note);
  void allNotesOff();

  /// Clamped to the parameter's range (and rounded if it is an integer).
  void setParam(ParamId id, float value);
  [[nodiscard]] float param(ParamId id) const { return params_[static_cast<std::size_t>(id)]; }

  /// Writes `n` mono samples into `out`, any block size.
  void process(float* out, int n);

  [[nodiscard]] int activeVoices() const { return voices_.activeVoices(); }

 private:
  void renderChunk(float* out, int n);
  void updateSmoothing();

  double sampleRate_ = 48000.0;
  std::array<float, kParamCount> params_{};
  VoiceManager voices_;
  VoiceParams voiceParams_;
  int untilNextUpdate_ = 0;      // samples left in the current control chunk
  float smoothCutoffLog2_ = 0.0f;  // cutoff, smoothed on a log scale
  float smoothGain_ = 0.0f;        // linear master gain, smoothed per sample
  float gainCoefficient_ = 0.0f;
  float chunkCoefficient_ = 0.0f;
};

}  // namespace polysynth
