#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "analysis/chords.hpp"
#include "analysis/notes.hpp"
#include "analysis/smoothing.hpp"
#include "analysis/spectrum.hpp"

namespace polysynth {

/// Log-spaced bands for the spectrum display, 30 Hz to 8 kHz.
inline constexpr int kSpectrumBands = 96;
using SpectrumBands = std::array<float, kSpectrumBands>;  // 0 (-80 dB) to 1 (0 dB)

/// The whole detection pipeline over a rolling history of samples:
/// window -> FFT -> peaks -> harmonic suppression -> notes -> chroma ->
/// chord -> smoothing.
///
/// Owns all of its buffers (allocated in the constructor) and shares no
/// state with the synth, so it can run on the audio thread (the web build)
/// or on its own thread fed by a FIFO (the JUCE build).
class Analyzer {
 public:
  explicit Analyzer(double sampleRate = 48000.0, std::size_t frameSize = 8192);

  /// Clears the history and results; analyses ~30 times per second.
  void prepare(double sampleRate);

  /// Appends samples to the history without analysing.
  void push(const float* in, int n);

  /// Appends samples, and runs the pipeline if 1/30 s of new audio has
  /// arrived since the last run. Returns true when the results changed.
  bool analyze(const float* in, int n);

  /// Runs the pipeline on the latest frame now.
  void run();

  /// Copies the latest `n` samples (oldest first) into `out`; n <= capacity().
  void latest(float* out, int n) const;
  [[nodiscard]] int capacity() const { return static_cast<int>(history_.size()); }
  [[nodiscard]] double sampleRate() const { return sampleRate_; }
  /// Samples pushed since prepare(): the absolute position of the newest + 1.
  [[nodiscard]] std::uint64_t samplesSeen() const { return samplesSeen_; }

  [[nodiscard]] const DetectedNotes& notes() const { return notes_.notes(); }
  [[nodiscard]] const Chord& chord() const { return chords_.chord(); }
  [[nodiscard]] const Chroma& chroma() const { return chroma_; }
  [[nodiscard]] const SpectrumBands& spectrum() const { return bands_; }
  [[nodiscard]] const Label& readout() const { return readout_; }

 private:
  void updateBands();

  double sampleRate_;
  std::size_t frameSize_;
  int hop_ = 1600;
  int sinceLastRun_ = 0;

  std::vector<float> history_;  // ring buffer
  std::size_t writeIndex_ = 0;
  std::uint64_t samplesSeen_ = 0;
  std::vector<float> frame_;    // the latest frame, unrolled

  Spectrum spectrum_;
  NoteTracker notes_;
  ChordTracker chords_;
  Chroma chroma_{};
  SpectrumBands bands_{};
  Label readout_{};
};

}  // namespace polysynth
