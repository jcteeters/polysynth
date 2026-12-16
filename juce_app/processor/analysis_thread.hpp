#pragma once

#include <atomic>
#include <cstdint>
#include <vector>

#include <juce_core/juce_core.h>

#include "detector.hpp"
#include "processor/audio_fifo.hpp"

namespace polysynth::app {

/// Everything the UI draws from one pass of the detector.
struct AnalysisSnapshot {
  DetectedNotes notes;
  Chord chord;
  Label readout{};
  SpectrumBands spectrum{};
  Chroma chroma{};
  ScopeFrame scope;
  std::uint64_t serial = 0;  // goes up by one per snapshot
};

/// Runs note and chord detection and builds scope frames off the audio
/// thread.
///
/// The audio thread only copies samples into a lock-free FIFO (push).
/// About 60 times a second this thread drains the FIFO into its own
/// Detector, builds a scope frame and publishes a snapshot, which the UI
/// copies out (read). The lock around the snapshot is shared by this
/// thread and the UI only, never the audio thread.
class AnalysisThread final : private juce::Thread {
 public:
  AnalysisThread();
  ~AnalysisThread() override;

  /// Message thread, while audio is stopped (prepareToPlay).
  void start(double sampleRate);
  void stop();

  /// Audio thread. Never blocks.
  void push(const float* samples, int n) noexcept { fifo_.write(samples, n); }

  /// Any thread. Takes effect on the next scope frame.
  void setScopeSettings(const ScopeSettings& settings) noexcept;

  /// Message thread. Copies the latest snapshot into `out` if it is newer
  /// than `out.serial`; returns true if it did.
  bool read(AnalysisSnapshot& out);

 private:
  void run() override;
  void publish();

  AudioFifo fifo_;
  Detector detector_;
  std::vector<float> chunk_;
  std::atomic<float> windowSeconds_;
  std::atomic<bool> lockToPitch_;

  juce::SpinLock snapshotLock_;
  AnalysisSnapshot snapshot_;
};

}  // namespace polysynth::app
