#pragma once

#include <array>

#include "analysis/chords.hpp"
#include "analysis/notes.hpp"

namespace polysynth {

/// Hysteresis for the notes list, one counter pair per MIDI note.
///
/// A note appears after `onFrames` consecutive detections and disappears
/// after `offFrames` consecutive misses, so a single noisy frame during an
/// attack or a decay doesn't make the list flicker.
class NoteTracker {
 public:
  struct Settings {
    int onFrames = 2;
    int offFrames = 3;
  };

  NoteTracker() = default;
  explicit NoteTracker(Settings settings) : settings_(settings) {}

  /// Feeds one frame of raw detections; returns the stable notes.
  const DetectedNotes& update(const DetectedNotes& raw);
  [[nodiscard]] const DetectedNotes& notes() const { return stable_; }
  void reset();

 private:
  struct State {
    int hits = 0;    // consecutive frames detected
    int misses = 0;  // consecutive frames missing
    bool shown = false;
    DetectedNote last{};
  };
  Settings settings_;
  std::array<State, 128> states_{};
  DetectedNotes stable_;
};

/// Hysteresis for the chord readout.
///
/// A different chord replaces the shown one only after it has been the
/// best match for `changeFrames` frames in a row, and the readout clears
/// only after `clearFrames` frames with no chord, so a label never flickers
/// between two readings.
class ChordTracker {
 public:
  struct Settings {
    int changeFrames = 3;
    int clearFrames = 4;
  };

  ChordTracker() = default;
  explicit ChordTracker(Settings settings) : settings_(settings) {}

  const Chord& update(const Chord& candidate);
  [[nodiscard]] const Chord& chord() const { return shown_; }
  void reset();

 private:
  Settings settings_;
  Chord shown_;
  Chord pending_;
  int pendingFrames_ = 0;
  int emptyFrames_ = 0;
};

}  // namespace polysynth
