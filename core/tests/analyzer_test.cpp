#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "analysis/analyzer.hpp"
#include "analysis/smoothing.hpp"
#include "engine.hpp"
#include "signals.hpp"

using namespace polysynth;
using namespace polysynth::test;

namespace {

DetectedNotes notesWith(std::initializer_list<int> midis) {
  DetectedNotes n;
  for (int m : midis) n.items[static_cast<std::size_t>(n.count++)] = {m, 0.0f, 0.0f, 0.3f};
  return n;
}

Chord chordNamed(std::initializer_list<int> pitchClasses, int bass) {
  Chroma c{};
  for (int pc : pitchClasses) c[static_cast<std::size_t>(pc)] = 1.0f;
  return matchChord(c, bass);
}

int shownCount(const NoteTracker& t) { return t.notes().count; }

/// Plays `seconds` of the engine in 128-sample blocks (the browser's block
/// size), feeding every block to its own analyzer, as the web build does.
void play(Engine& e, double seconds) {
  float block[128];
  for (int done = 0; done < seconds * kSampleRate; done += 128) {
    e.process(block, 128);
    e.analyze(block, 128);
  }
}

std::string readout(const Engine& e) { return e.getReadout().data(); }

}  // namespace

TEST(NoteTracker, ANoteNeedsTwoFramesToAppearAndThreeToGo) {
  NoteTracker t;
  t.update(notesWith({60}));
  EXPECT_EQ(shownCount(t), 0);
  t.update(notesWith({60}));
  EXPECT_EQ(shownCount(t), 1);
  t.update(notesWith({}));
  t.update(notesWith({}));
  EXPECT_EQ(shownCount(t), 1);  // still holding through two misses
  t.update(notesWith({}));
  EXPECT_EQ(shownCount(t), 0);
}

TEST(NoteTracker, IgnoresOneFrameGlitches) {
  NoteTracker t;
  for (int i = 0; i < 10; ++i) t.update(i == 5 ? notesWith({60, 61}) : notesWith({60}));
  ASSERT_EQ(shownCount(t), 1);
  EXPECT_EQ(t.notes().items[0].midi, 60);
}

TEST(ChordTracker, DoesNotFlickerBetweenTwoReadings) {
  ChordTracker t;
  const Chord c = chordNamed({0, 4, 7}, 0), am = chordNamed({9, 0, 4}, 9);
  for (int i = 0; i < 3; ++i) t.update(c);
  ASSERT_EQ(std::string(t.chord().name.data()), "C");
  for (int i = 0; i < 10; ++i) t.update(i % 2 ? c : am);  // alternating readings
  EXPECT_EQ(std::string(t.chord().name.data()), "C");
}

TEST(ChordTracker, ChangesAfterThreeFramesAndClearsAfterFour) {
  ChordTracker t;
  const Chord c = chordNamed({0, 4, 7}, 0), am = chordNamed({9, 0, 4}, 9);
  for (int i = 0; i < 3; ++i) t.update(c);
  t.update(am);
  t.update(am);
  EXPECT_EQ(std::string(t.chord().name.data()), "C");
  t.update(am);
  EXPECT_EQ(std::string(t.chord().name.data()), "Am");
  for (int i = 0; i < 3; ++i) t.update({});
  EXPECT_TRUE(t.chord().valid);
  t.update({});
  EXPECT_FALSE(t.chord().valid);
}

TEST(Analyzer, RunsAboutThirtyTimesASecond) {
  Analyzer a(kSampleRate);
  std::vector<float> block(128, 0.0f);
  int runs = 0;
  for (int i = 0; i < 375; ++i) runs += a.analyze(block.data(), 128) ? 1 : 0;  // one second
  EXPECT_NEAR(runs, 30, 1);
}

TEST(Analyzer, LatestReturnsTheNewestSamplesInOrder) {
  Analyzer a(kSampleRate, 16);
  std::vector<float> ramp(40);
  for (std::size_t i = 0; i < ramp.size(); ++i) ramp[i] = static_cast<float>(i);
  a.push(ramp.data(), 40);
  float out[5];
  a.latest(out, 5);
  EXPECT_EQ(std::vector<float>(out, out + 5), std::vector<float>({35, 36, 37, 38, 39}));
}

TEST(Analyzer, ReadsTheSynthLiveFromBlocks) {
  Engine e(kSampleRate);
  EXPECT_EQ(readout(e), "\xE2\x80\x94");
  for (int n : {52, 60, 67}) e.noteOn(n);
  play(e, 0.5);
  EXPECT_EQ(readout(e), "C/E");
  EXPECT_EQ(e.getDetectedNotes().count, 3);
  for (std::size_t pc = 0; pc < 12; ++pc) {
    const bool inChord = pc == 0 || pc == 4 || pc == 7;
    EXPECT_EQ(e.getChroma()[pc] > 0.15f, inChord) << "pitch class " << pc;
  }

  e.allNotesOff();
  play(e, 1.0);  // release (0.4 s) plus the frame and hysteresis
  EXPECT_EQ(readout(e), "\xE2\x80\x94");
  EXPECT_EQ(e.getDetectedNotes().count, 0);
}

TEST(Analyzer, ShowsASingleNoteByName) {
  Engine e(kSampleRate);
  e.noteOn(57);
  play(e, 0.5);
  EXPECT_EQ(readout(e), "A");
  ASSERT_EQ(e.getDetectedNotes().count, 1);
  EXPECT_NEAR(e.getDetectedNotes().items[0].hz, 220.0f, 0.5f);
}

TEST(Analyzer, SpectrumBandsPeakAtThePlayedNote) {
  Engine e(kSampleRate);
  e.setParam(oscParam(0, OscField::Wave), 0.0f);  // sine: one peak
  e.noteOn(69);
  play(e, 0.4);
  const auto& bands = e.getSpectrum();
  const auto loudest = std::max_element(bands.begin(), bands.end()) - bands.begin();
  // Band edges are 30 Hz * (8000/30)^(b/96); 440 Hz falls in band 46.
  EXPECT_EQ(loudest, 46);
}
