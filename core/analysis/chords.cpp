#include "analysis/chords.hpp"

#include <algorithm>
#include <cstdio>
#include <string_view>

namespace polysynth {

namespace {

struct ChordTemplate {
  ChordQuality quality;
  std::string_view suffix;
  std::array<int, 4> intervals;  // semitones above the root, -1 = unused
};

// Earlier entries win exact ties when the bass doesn't decide.
constexpr std::array<ChordTemplate, 10> kTemplates{{
    {ChordQuality::Major, "", {0, 4, 7, -1}},
    {ChordQuality::Minor, "m", {0, 3, 7, -1}},
    {ChordQuality::Dominant7, "7", {0, 4, 7, 10}},
    {ChordQuality::Minor7, "m7", {0, 3, 7, 10}},
    {ChordQuality::Major7, "maj7", {0, 4, 7, 11}},
    {ChordQuality::HalfDiminished7, "m7b5", {0, 3, 6, 10}},
    {ChordQuality::Diminished, "dim", {0, 3, 6, -1}},
    {ChordQuality::Augmented, "aug", {0, 4, 8, -1}},
    {ChordQuality::Sus4, "sus4", {0, 5, 7, -1}},
    {ChordQuality::Sus2, "sus2", {0, 2, 7, -1}},
}};

constexpr float kTie = 1e-4f;

const ChordTemplate& templateFor(ChordQuality q) {
  return *std::find_if(kTemplates.begin(), kTemplates.end(), [q](const ChordTemplate& t) { return t.quality == q; });
}

}  // namespace

Chroma chromaOf(const DetectedNotes& notes) {
  Chroma chroma{};
  for (int i = 0; i < notes.count; ++i) {
    const DetectedNote& n = notes.items[static_cast<std::size_t>(i)];
    chroma[static_cast<std::size_t>(pitchClass(n.midi))] += n.magnitude;
  }
  const float largest = *std::max_element(chroma.begin(), chroma.end());
  if (largest > 0.0f)
    for (float& c : chroma) c /= largest;
  return chroma;
}

Label chordName(int root, ChordQuality quality, int bassPitchClass) {
  Label out{};
  const std::string_view rootName = pitchClassName(root);
  const std::string_view suffix = templateFor(quality).suffix;
  if (bassPitchClass >= 0 && pitchClass(bassPitchClass) != pitchClass(root)) {
    const std::string_view bass = pitchClassName(bassPitchClass);
    std::snprintf(out.data(), out.size(), "%.*s%.*s/%.*s", static_cast<int>(rootName.size()), rootName.data(),
                  static_cast<int>(suffix.size()), suffix.data(), static_cast<int>(bass.size()), bass.data());
  } else {
    std::snprintf(out.data(), out.size(), "%.*s%.*s", static_cast<int>(rootName.size()), rootName.data(),
                  static_cast<int>(suffix.size()), suffix.data());
  }
  return out;
}

Chord matchChord(const Chroma& chroma, int bassPitchClass, const ChordSettings& settings) {
  std::array<bool, 12> sounding{};
  int soundingCount = 0;
  for (std::size_t pc = 0; pc < 12; ++pc) {
    sounding[pc] = chroma[pc] >= settings.presence;
    soundingCount += sounding[pc] ? 1 : 0;
  }
  Chord best;
  if (soundingCount < 3) return best;

  float bestScore = 0.0f;
  bool bestOnBass = false;
  for (int root = 0; root < 12; ++root) {
    for (const ChordTemplate& t : kTemplates) {
      std::array<bool, 12> inChord{};
      bool complete = true;
      for (int interval : t.intervals) {
        if (interval < 0) continue;
        const auto pc = static_cast<std::size_t>((root + interval) % 12);
        inChord[pc] = true;
        complete = complete && sounding[pc];
      }
      if (!complete) continue;

      float score = 0.0f;
      int extras = 0;
      for (std::size_t pc = 0; pc < 12; ++pc) {
        if (!sounding[pc]) continue;
        if (inChord[pc]) {
          score += chroma[pc];
        } else {
          score -= chroma[pc];
          ++extras;
        }
      }
      if (extras > settings.maxExtraNotes) continue;

      const bool onBass = root == pitchClass(bassPitchClass);
      const bool better = !best.valid || score > bestScore + kTie || (score > bestScore - kTie && onBass && !bestOnBass);
      if (better) {
        best.valid = true;
        best.root = root;
        best.quality = t.quality;
        bestScore = score;
        bestOnBass = onBass;
      }
    }
  }
  if (!best.valid) return best;

  best.bass = pitchClass(bassPitchClass);
  const int bassInterval = pitchClass(best.bass - best.root);
  const auto& intervals = templateFor(best.quality).intervals;
  const auto position = std::find(intervals.begin(), intervals.end(), bassInterval);
  best.inversion = position == intervals.end() ? 0 : static_cast<int>(position - intervals.begin());
  best.name = chordName(best.root, best.quality, best.bass);
  return best;
}

Label readoutText(const Chord& chord, const DetectedNotes& notes) {
  if (chord.valid) return chord.name;
  Label out{};
  std::array<bool, 12> classes{};
  int distinct = 0, lastClass = -1;
  for (int i = 0; i < notes.count; ++i) {
    const int pc = pitchClass(notes.items[static_cast<std::size_t>(i)].midi);
    if (!classes[static_cast<std::size_t>(pc)]) {
      classes[static_cast<std::size_t>(pc)] = true;
      ++distinct;
      lastClass = pc;
    }
  }
  if (distinct == 1) {
    const std::string_view name = pitchClassName(lastClass);
    std::snprintf(out.data(), out.size(), "%.*s", static_cast<int>(name.size()), name.data());
  } else {
    std::snprintf(out.data(), out.size(), "\xE2\x80\x94");  // em dash, UTF-8
  }
  return out;
}

}  // namespace polysynth
