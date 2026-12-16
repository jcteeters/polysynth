#pragma once

#include <array>
#include <string_view>

namespace polysynth {

/// MIDI note number (fractional) for a frequency, A4 = 69 = 440 Hz.
[[nodiscard]] double hzToMidi(double hz);

/// Pitch class 0-11 (C = 0) of a MIDI note.
[[nodiscard]] constexpr int pitchClass(int midi) { return ((midi % 12) + 12) % 12; }

/// "C", "C#", "D", "Eb", ... "B" for a pitch class: the usual chord-chart
/// spellings (C#, Eb, F#, Ab, Bb), not key-aware.
[[nodiscard]] std::string_view pitchClassName(int pitchClass);

/// Short fixed-size text, so labels can cross into JavaScript or a GUI
/// without allocating. Always null-terminated.
using Label = std::array<char, 16>;

/// "E4", "C#2": note name plus octave (middle C = C4 = 60).
[[nodiscard]] Label noteLabel(int midi);

}  // namespace polysynth
