#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <string>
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
  e.setParam(oscParam(0, OscField::Wave), 0.0f);  // sine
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
  e.setParam(oscParam(0, OscField::Wave), 2.4f);
  EXPECT_EQ(e.param(oscParam(0, OscField::Wave)), 2.0f);
  e.setParam(ParamId::AmpSustain, std::nanf(""));
  EXPECT_EQ(e.param(ParamId::AmpSustain), spec(ParamId::AmpSustain).defaultValue);  // ignored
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
  e.setParam(oscParam(0, OscField::Wave), 2.0f);  // square
  for (int note = 48; note < 64; ++note) e.noteOn(note, 1.0f);
  EXPECT_LE(peak(render(e, 9600)), 1.0f);
}

TEST(Engine, GainChangesGlideInsteadOfJumping) {
  Engine e(kSampleRate);
  e.setParam(oscParam(0, OscField::Wave), 0.0f);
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

namespace {

/// RMS of `n` samples rendered now.
float rms(Engine& e, int n) {
  const auto x = render(e, n);
  double sum = 0.0;
  for (float s : x) sum += static_cast<double>(s) * s;
  return static_cast<float>(std::sqrt(sum / n));
}

/// Plays `seconds` in 128-sample blocks, analysing each, as the web build does.
void playAndAnalyze(Engine& e, double seconds) {
  float block[128];
  for (int done = 0; done < seconds * kSampleRate; done += 128) {
    e.process(block, 128);
    e.analyze(block, 128);
  }
}

}  // namespace

TEST(ParamSpecs, OscillatorParametersAreLaidOutBySlot) {
  for (int slot = 0; slot < kOscillators; ++slot) {
    const std::string prefix = "osc" + std::to_string(slot + 1) + "_";
    EXPECT_EQ(spec(oscParam(slot, OscField::On)).id, prefix + "on");
    EXPECT_EQ(spec(oscParam(slot, OscField::Wave)).id, prefix + "wave");
    EXPECT_EQ(spec(oscParam(slot, OscField::Octave)).id, prefix + "octave");
    EXPECT_EQ(spec(oscParam(slot, OscField::Detune)).id, prefix + "detune");
    EXPECT_EQ(spec(oscParam(slot, OscField::Level)).id, prefix + "level");
    EXPECT_EQ(spec(oscParam(slot, OscField::On)).defaultValue, slot == 0 ? 1.0f : 0.0f);
  }
  EXPECT_EQ(spec(ParamId::Cutoff).id, "cutoff");
}

TEST(Engine, StartsAsOneUnfilteredSawHeldAtFullLevel) {
  Engine e(kSampleRate);
  EXPECT_EQ(e.param(oscParam(0, OscField::Wave)), 1.0f);  // saw
  EXPECT_EQ(e.param(ParamId::Cutoff), 20000.0f);
  EXPECT_EQ(e.param(ParamId::EnvAmount), 0.0f);
  e.noteOn(57);
  render(e, 4800);
  const float early = rms(e, 4800), late = rms(e, 24000);
  EXPECT_NEAR(late, early, early * 0.01f);  // no decay while held
  // A saw's RMS is 1/sqrt(3) of its peak; through the default gain and the
  // open filter it is still nearly that.
  const float gain = std::pow(10.0f, spec(ParamId::Gain).defaultValue / 20.0f);
  EXPECT_NEAR(late, gain / std::sqrt(3.0f), 0.05f * gain);
}

TEST(Engine, IsSilentWithEveryOscillatorOff) {
  Engine e(kSampleRate);
  e.setParam(oscParam(0, OscField::On), 0.0f);
  e.noteOn(60);
  EXPECT_EQ(peak(render(e, 4800)), 0.0f);
}

TEST(Engine, ASecondOscillatorAnOctaveUpIsHeard) {
  Engine e(kSampleRate);
  e.setParam(oscParam(0, OscField::Wave), 0.0f);  // sine
  e.setParam(oscParam(1, OscField::On), 1.0f);
  e.setParam(oscParam(1, OscField::Wave), 0.0f);
  e.setParam(oscParam(1, OscField::Octave), 1.0f);
  e.noteOn(57);
  playAndAnalyze(e, 0.5);
  const DetectedNotes& notes = e.getDetectedNotes();
  ASSERT_EQ(notes.count, 2);
  EXPECT_EQ(notes.items[0].midi, 57);
  EXPECT_EQ(notes.items[1].midi, 69);
}

TEST(Engine, DetuneShiftsAnOscillatorInCents) {
  Engine e(kSampleRate);
  e.setParam(oscParam(0, OscField::Wave), 0.0f);
  e.setParam(oscParam(0, OscField::Detune), 30.0f);
  e.noteOn(69);
  playAndAnalyze(e, 0.5);
  ASSERT_EQ(e.getDetectedNotes().count, 1);
  EXPECT_EQ(e.getDetectedNotes().items[0].midi, 69);
  EXPECT_NEAR(e.getDetectedNotes().items[0].cents, 30.0f, 2.0f);
}

TEST(Engine, TheFilterEnvelopeOpensTheFilterAndClosesIt) {
  // Cutoff far below the note, swept 6 octaves up by an envelope that
  // decays to 0: bright at first, then nearly silent.
  auto brightness = [](float amount) {
    Engine e(kSampleRate);
    e.setParam(ParamId::Cutoff, 60.0f);
    e.setParam(ParamId::EnvAmount, amount);
    e.setParam(ParamId::FilterDecay, 0.2f);
    render(e, 4800);  // let the cutoff glide down to 60 Hz first
    e.noteOn(69);
    const float early = rms(e, 960);  // first 20 ms
    render(e, 24000);
    return std::pair{early, rms(e, 4800)};
  };
  const auto [sweptEarly, sweptLate] = brightness(6.0f);
  const auto [flatEarly, flatLate] = brightness(0.0f);
  EXPECT_GT(sweptEarly, 5.0f * flatEarly);  // opened by the envelope
  EXPECT_NEAR(sweptLate, flatLate, 0.2f * flatLate);  // and closed again
}
