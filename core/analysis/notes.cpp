#include "analysis/notes.hpp"

#include <algorithm>
#include <cmath>

#include "analysis/pitch.hpp"

namespace polysynth {

namespace {

/// True if `peak` is explained as a harmonic of `note`.
bool isHarmonicOf(const Peak& peak, const DetectedNote& note, const NoteSettings& s) {
  const double ratio = static_cast<double>(peak.hz) / note.hz;
  const double n = std::round(ratio);
  if (n < 2.0 || n > s.maxHarmonic) return false;
  const double cents = std::abs(1200.0 * std::log2(ratio / n));
  if (cents > s.harmonicCents) return false;
  const double expected = std::min(1.0, s.harmonicWeight / n) * note.magnitude;
  return peak.magnitude <= expected;
}

}  // namespace

DetectedNotes detectNotes(const Peaks& peaks, const NoteSettings& settings) {
  DetectedNotes found;
  for (int i = 0; i < peaks.count; ++i) {
    const Peak& peak = peaks.items[static_cast<std::size_t>(i)];
    const auto begin = found.items.begin(), end = begin + found.count;
    if (std::any_of(begin, end, [&](const DetectedNote& n) { return isHarmonicOf(peak, n, settings); })) continue;

    const double midiExact = hzToMidi(peak.hz);
    const int midi = static_cast<int>(std::lround(midiExact));
    const DetectedNote note{midi, peak.hz, static_cast<float>(100.0 * (midiExact - midi)), peak.magnitude};

    // Two peaks on the same note (e.g. beating): keep the stronger.
    const auto same = std::find_if(begin, end, [&](const DetectedNote& n) { return n.midi == midi; });
    if (same != end) {
      if (note.magnitude > same->magnitude) *same = note;
    } else if (found.count < kMaxNotes) {
      found.items[static_cast<std::size_t>(found.count++)] = note;
    }
  }

  // Drop notes far quieter than the strongest: leakage and noise.
  float strongest = 0.0f;
  for (int i = 0; i < found.count; ++i) strongest = std::max(strongest, found.items[static_cast<std::size_t>(i)].magnitude);
  const auto end = std::remove_if(found.items.begin(), found.items.begin() + found.count, [&](const DetectedNote& n) {
    return n.magnitude < strongest * settings.relativeFloor;
  });
  found.count = static_cast<int>(end - found.items.begin());
  return found;
}

}  // namespace polysynth
