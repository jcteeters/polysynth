#pragma once

#include <array>

#include "analysis/peaks.hpp"

namespace polysynth {

struct DetectedNote {
  int midi;         // nearest equal-tempered note
  float hz;         // measured frequency
  float cents;      // deviation from `midi`, -50 to +50
  float magnitude;  // spectral magnitude of the fundamental
};

inline constexpr int kMaxNotes = 16;

struct DetectedNotes {
  std::array<DetectedNote, kMaxNotes> items{};
  int count = 0;  // sorted by pitch, lowest first
};

struct NoteSettings {
  float harmonicCents = 35.0f;  // how close a peak must be to n*f to count as a harmonic
  int maxHarmonic = 200;        // covers every harmonic below PeakSettings::maxHz
  float harmonicWeight = 2.0f;  // see detectNotes
  float relativeFloor = 0.06f;  // drop notes 24 dB below the strongest
};

/// Turns spectral peaks into notes by suppressing harmonics.
///
/// Every pitched sound has peaks at f, 2f, 3f... so a single saw would
/// otherwise read as a dozen notes. Peaks are taken lowest first; a peak
/// within `harmonicCents` of the n-th harmonic of a note already found is
/// treated as that harmonic unless it is stronger than harmonics normally
/// are, i.e. above `harmonicWeight / n` of that note's magnitude (capped
/// at 1). A louder peak is kept as a real note, so a fifth an octave up
/// played over a bass note still shows.
[[nodiscard]] DetectedNotes detectNotes(const Peaks& peaks, const NoteSettings& settings = {});

}  // namespace polysynth
