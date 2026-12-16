#pragma once

#include <vector>

#include "analysis/analyzer.hpp"
#include "scope/scope.hpp"

namespace polysynth {

/// The analysis half of the core: note and chord detection plus the
/// oscilloscope, over whatever audio it is fed (the synth's output or a
/// microphone).
///
/// It shares nothing with the synth, so a front end can run it on its own
/// thread: the JUCE app feeds it from a lock-free FIFO, the web build runs
/// it in the AudioWorklet right after synthesis. Buffers are allocated in
/// the constructor; nothing after that allocates.
class Detector {
 public:
  explicit Detector(double sampleRate = 48000.0);

  /// Clears all history and results.
  void prepare(double sampleRate);

  /// Feeds samples; detection runs about 30 times a second. Returns true
  /// when the results changed.
  bool analyze(const float* in, int n) { return analyzer_.analyze(in, n); }

  [[nodiscard]] const DetectedNotes& notes() const { return analyzer_.notes(); }
  [[nodiscard]] const Chord& chord() const { return analyzer_.chord(); }
  [[nodiscard]] const Label& readout() const { return analyzer_.readout(); }
  [[nodiscard]] const SpectrumBands& spectrum() const { return analyzer_.spectrum(); }
  [[nodiscard]] const Chroma& chroma() const { return analyzer_.chroma(); }

  /// Builds a new oscilloscope frame from the latest audio, locked to the
  /// lowest detected note. Call at display rate (~60 Hz).
  const ScopeFrame& scopeFrame();
  void setScopeSettings(const ScopeSettings& settings) { scope_.setSettings(settings); }

 private:
  Analyzer analyzer_;
  Scope scope_;
  std::vector<float> scopeHistory_;
};

}  // namespace polysynth
