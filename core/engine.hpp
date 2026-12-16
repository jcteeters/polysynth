#pragma once

#include <array>

#include "detector.hpp"
#include "params.hpp"
#include "synth/voice_manager.hpp"

namespace polysynth {

/// The public API of the core: the only header the JUCE app and the
/// WebAssembly module include.
///
/// Real-time safe: after construction nothing allocates, locks or does I/O.
/// Synthesis (notes, params, process) and analysis (analyze and the
/// getters, which forward to a Detector) share no state, so the two halves
/// may run on different threads. A front end that wants that split can also
/// own a separate Detector, as the JUCE app does.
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

  /// Feeds audio to the detector: the synth's own output or an external
  /// input such as a microphone. Runs detection about 30 times a second;
  /// returns true when the results below changed.
  bool analyze(const float* in, int n) { return detector_.analyze(in, n); }

  [[nodiscard]] const DetectedNotes& getDetectedNotes() const { return detector_.notes(); }
  [[nodiscard]] const Chord& getChord() const { return detector_.chord(); }
  [[nodiscard]] const Label& getReadout() const { return detector_.readout(); }
  [[nodiscard]] const SpectrumBands& getSpectrum() const { return detector_.spectrum(); }
  [[nodiscard]] const Chroma& getChroma() const { return detector_.chroma(); }

  /// Builds a new oscilloscope frame from the analysed audio, locked to
  /// the lowest detected note. Call at display rate (~60 Hz).
  const ScopeFrame& getScopeFrame() { return detector_.scopeFrame(); }
  void setScopeSettings(const ScopeSettings& settings) { detector_.setScopeSettings(settings); }

 private:
  void renderChunk(float* out, int n);
  void updateSmoothing();

  double sampleRate_ = 48000.0;
  std::array<float, kParamCount> params_{};
  VoiceManager voices_;
  Detector detector_;
  VoiceParams voiceParams_;
  int untilNextUpdate_ = 0;      // samples left in the current control chunk
  float smoothCutoffLog2_ = 0.0f;  // cutoff, smoothed on a log scale
  float smoothGain_ = 0.0f;        // linear master gain, smoothed per sample
  float gainCoefficient_ = 0.0f;
  float chunkCoefficient_ = 0.0f;
};

}  // namespace polysynth
