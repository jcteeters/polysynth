#include "analysis/pitch.hpp"

#include <cmath>
#include <cstdio>

namespace polysynth {

namespace {
// The spellings most chord charts use: sharps for C# and F#, flats otherwise.
constexpr std::array<std::string_view, 12> kNames{"C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};
}

double hzToMidi(double hz) { return 69.0 + 12.0 * std::log2(hz / 440.0); }

std::string_view pitchClassName(int pc) { return kNames[static_cast<std::size_t>(pitchClass(pc))]; }

Label noteLabel(int midi) {
  Label out{};
  const int octave = (midi - pitchClass(midi)) / 12 - 1;
  const std::string_view name = pitchClassName(midi);
  std::snprintf(out.data(), out.size(), "%.*s%d", static_cast<int>(name.size()), name.data(), octave);
  return out;
}

}  // namespace polysynth
