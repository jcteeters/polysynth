#pragma once

#include <array>
#include <vector>

#include "analysis/analyzer.hpp"
#include "params.hpp"
#include "scope/scope.hpp"
#include "synth/voice_manager.hpp"

namespace polysynth {

/// The public API of the core: the only header the JUCE app and the
/// WebAssembly module include.
///
/// Real-time safe: after construction nothing allocates, locks or does I/O.
/// Synthesis (notes, params, process) and analysis (analyze and the
/// getters) share no state: each half must stay on one thread, but the two
/// halves may run on different threads.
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
  bool analyze(const float* in, int n) { return analyzer_.analyze(in, n); }

  [[nodiscard]] const DetectedNotes& getDetectedNotes() const { return analyzer_.notes(); }
  [[nodiscard]] const Chord& getChord() const { return analyzer_.chord(); }
  [[nodiscard]] const Label& getReadout() const { return analyzer_.readout(); }
  [[nodiscard]] const SpectrumBands& getSpectrum() const { return analyzer_.spectrum(); }
  [[nodiscard]] const Chroma& getChroma() const { return analyzer_.chroma(); }

  /// Builds a new oscilloscope frame from the analysed audio, locked to
  /// the lowest detected note. Call at display rate (~60 Hz), on the
  /// analysis thread.
  const ScopeFrame& getScopeFrame();
  void setScopeSettings(const ScopeSettings& settings) { scope_.setSettings(settings); }

 private:
  void renderChunk(float* out, int n);
  void updateSmoothing();

  double sampleRate_ = 48000.0;
  std::array<float, kParamCount> params_{};
  VoiceManager voices_;
  Analyzer analyzer_;
  Scope scope_;
  std::vector<float> scopeHistory_;  // sized once in the constructor
  VoiceParams voiceParams_;
  int untilNextUpdate_ = 0;      // samples left in the current control chunk
  float smoothCutoffLog2_ = 0.0f;  // cutoff, smoothed on a log scale
  float smoothGain_ = 0.0f;        // linear master gain, smoothed per sample
  float gainCoefficient_ = 0.0f;
  float chunkCoefficient_ = 0.0f;
};

}  // namespace polysynth
