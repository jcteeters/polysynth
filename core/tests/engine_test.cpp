#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <vector>

#include "engine.hpp"

using namespace polysynth;

namespace {

constexpr double kSampleRate = 48000.0;

std::vector<float> render(Engine& e, int n) {
  std::vector<float> out(static_cast<std::size_t>(n));
  e.process(out.data(), n);
  return out;
}

float peak(const std::vector<float>& x) {
  float p = 0.0f;
  for (float s : x) p = std::max(p, std::abs(s));
  return p;
}

}  // namespace

TEST(ParamSpecs, DefaultsAreInsideTheirRanges) {
  for (const ParamSpec& s : kParamSpecs) {
    EXPECT_LE(s.min, s.defaultValue) << s.id;
    EXPECT_LE(s.defaultValue, s.max) << s.id;
    EXPECT_FALSE(s.id.empty());
  }
}

TEST(Engine, IsSilentWithNoNotes) {
  Engine e(kSampleRate);
  EXPECT_EQ(peak(render(e, 4800)), 0.0f);
}

TEST(Engine, PlaysANoteAtItsPitch) {
  Engine e(kSampleRate);
  e.setParam(ParamId::Waveform, 0.0f);  // sine
  e.setParam(ParamId::Cutoff, 20000.0f);
  e.noteOn(69);  // A4
  const auto out = render(e, 48000);
  int crossings = 0;
  for (std::size_t i = 1; i < out.size(); ++i)
    if (out[i - 1] < 0.0f && out[i] >= 0.0f) ++crossings;
  EXPECT_NEAR(crossings, 440, 1);
}

TEST(Engine, ClampsAndRoundsParameters) {
  Engine e(kSampleRate);
  e.setParam(ParamId::Cutoff, 1e9f);
  EXPECT_EQ(e.param(ParamId::Cutoff), 20000.0f);
  e.setParam(ParamId::Waveform, 2.4f);
  EXPECT_EQ(e.param(ParamId::Waveform), 2.0f);
  e.setParam(ParamId::Sustain, std::nanf(""));
  EXPECT_EQ(e.param(ParamId::Sustain), spec(ParamId::Sustain).defaultValue);  // ignored
}

TEST(Engine, VoicesParameterLimitsPolyphony) {
  Engine e(kSampleRate);
  e.setParam(ParamId::Voices, 3.0f);
  for (int note = 60; note < 66; ++note) e.noteOn(note);
  render(e, 256);
  EXPECT_EQ(e.activeVoices(), 3);
}

TEST(Engine, OutputStaysInRangeWithEveryVoiceAtFullVolume) {
  Engine e(kSampleRate);
  e.setParam(ParamId::Gain, 0.0f);
  e.setParam(ParamId::Waveform, 2.0f);  // square
  for (int note = 48; note < 64; ++note) e.noteOn(note, 1.0f);
  EXPECT_LE(peak(render(e, 9600)), 1.0f);
}

TEST(Engine, GainChangesGlideInsteadOfJumping) {
  Engine e(kSampleRate);
  e.setParam(ParamId::Waveform, 0.0f);
  e.setParam(ParamId::Gain, -60.0f);
  e.noteOn(45);
  render(e, 4800);
  e.setParam(ParamId::Gain, 0.0f);
  const auto out = render(e, 96);  // the next 2 ms
  EXPECT_LT(peak(out), 0.2f);      // far from full volume yet
}

TEST(Engine, BlockSizeDoesNotChangeTheOutput) {
  Engine whole(kSampleRate), pieces(kSampleRate);
  for (Engine* e : {&whole, &pieces}) {
    e->setParam(ParamId::Cutoff, 300.0f);
    e->noteOn(60);
    e->noteOn(64);
  }
  whole.setParam(ParamId::Cutoff, 5000.0f);  // a cutoff glide spanning many blocks
  pieces.setParam(ParamId::Cutoff, 5000.0f);

  const auto expected = render(whole, 4000);
  std::vector<float> actual;
  for (int size : {1, 7, 128, 13, 512, 3339}) {
    const auto part = render(pieces, size);
    actual.insert(actual.end(), part.begin(), part.end());
  }
  ASSERT_EQ(actual.size(), expected.size());
  for (std::size_t i = 0; i < expected.size(); ++i) ASSERT_EQ(actual[i], expected[i]) << "sample " << i;
}
