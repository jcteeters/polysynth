#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <vector>

#include "synth/voice_manager.hpp"

using namespace polysynth;

namespace {

constexpr double kSampleRate = 48000.0;

VoiceParams quickParams() {
  VoiceParams p;
  p.oscillators[0].waveform = Waveform::Sine;
  p.ampEnvelope = {.attack = 0.001f, .decay = 0.01f, .sustain = 0.8f, .release = 0.1f};
  return p;
}

VoiceManager makeManager(int limit) {
  VoiceManager m;
  m.prepare(kSampleRate);
  m.setVoiceLimit(limit);
  return m;
}

void run(VoiceManager& m, int samples, const VoiceParams& p = quickParams()) {
  std::vector<float> buffer(static_cast<std::size_t>(samples), 0.0f);
  m.render(buffer.data(), samples, p);
}

/// Which notes are sounding, in voice order (-1 = idle).
std::vector<int> notes(const VoiceManager& m) {
  std::vector<int> out;
  for (int i = 0; i < m.voiceLimit(); ++i) out.push_back(m.voice(i).active() ? m.voice(i).note() : -1);
  return out;
}

bool sounding(const VoiceManager& m, int note) {
  const auto n = notes(m);
  return std::find(n.begin(), n.end(), note) != n.end();
}

}  // namespace

TEST(MidiToHz, IsEqualTempered) {
  EXPECT_DOUBLE_EQ(midiToHz(69), 440.0);
  EXPECT_DOUBLE_EQ(midiToHz(81), 880.0);
  EXPECT_NEAR(midiToHz(60), 261.6256, 1e-4);
}

TEST(VoiceManager, PlaysAChordOnSeparateVoices) {
  VoiceManager m = makeManager(8);
  for (int note : {60, 64, 67}) m.noteOn(note, 1.0f);
  run(m, 64);
  EXPECT_EQ(m.activeVoices(), 3);
  EXPECT_TRUE(sounding(m, 60) && sounding(m, 64) && sounding(m, 67));
}

TEST(VoiceManager, RepeatingANoteReusesItsVoice) {
  VoiceManager m = makeManager(8);
  m.noteOn(60, 1.0f);
  m.noteOn(60, 1.0f);
  EXPECT_EQ(m.activeVoices(), 1);
}

TEST(VoiceManager, NoteOffReleasesAndTheVoiceFallsSilent) {
  VoiceManager m = makeManager(8);
  m.noteOn(60, 1.0f);
  run(m, 960);
  m.noteOff(60);
  EXPECT_EQ(m.activeVoices(), 1);  // still releasing
  run(m, 48000 / 10 + 10);         // longer than a full-scale 100 ms release
  EXPECT_EQ(m.activeVoices(), 0);
}

TEST(VoiceManager, StealsTheOldestHeldNoteWhenFull) {
  VoiceManager m = makeManager(4);
  for (int note : {60, 62, 64, 65}) {
    m.noteOn(note, 1.0f);
    run(m, 16);
  }
  m.noteOn(67, 1.0f);
  EXPECT_EQ(m.activeVoices(), 4);
  EXPECT_FALSE(sounding(m, 60));  // the first note gave up its voice
  EXPECT_TRUE(sounding(m, 62) && sounding(m, 64) && sounding(m, 65) && sounding(m, 67));
}

TEST(VoiceManager, PrefersStealingTheQuietestReleasingVoice) {
  VoiceManager m = makeManager(4);
  for (int note : {60, 62, 64, 65}) m.noteOn(note, 1.0f);
  run(m, 960);
  m.noteOff(62);
  run(m, 2400);  // 62 is halfway down its release
  m.noteOff(64);
  run(m, 240);   // 64 has only just started releasing
  m.noteOn(67, 1.0f);
  EXPECT_FALSE(sounding(m, 62));                // the quietest went first,
  EXPECT_TRUE(sounding(m, 60) && sounding(m, 64));  // not the oldest held note
}

TEST(VoiceManager, StolenVoiceDoesNotJumpInLevel) {
  VoiceManager m = makeManager(1);
  m.noteOn(60, 1.0f);
  run(m, 960);
  const float before = m.voice(0).level();
  m.noteOn(72, 1.0f);
  run(m, 1);
  EXPECT_NEAR(m.voice(0).level(), before, 0.05f);
  EXPECT_EQ(m.voice(0).note(), 72);
}

TEST(VoiceManager, LoweringTheLimitReleasesExtraVoices) {
  VoiceManager m = makeManager(8);
  for (int note = 60; note < 66; ++note) m.noteOn(note, 1.0f);
  run(m, 64);
  m.setVoiceLimit(2);
  run(m, 48000 / 5);
  EXPECT_EQ(m.activeVoices(), 2);
}

TEST(VoiceManager, MixesVoicesByAddition) {
  VoiceManager m = makeManager(8);
  VoiceParams p = quickParams();
  p.oscillators[0].waveform = Waveform::Square;
  m.noteOn(60, 0.5f);
  m.noteOn(72, 0.5f);
  std::vector<float> out(4800, 0.0f);
  m.render(out.data(), 4800, p);
  float peak = 0.0f;
  for (float s : out) peak = std::max(peak, std::abs(s));
  EXPECT_GT(peak, 0.75f);  // two half-velocity squares add up past either one
}
