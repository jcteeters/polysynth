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
    // The LFO and filter envelope move every voice setting each chunk.
    e->setParam(ParamId::EnvAmount, 2.0f);
    e->setParam(ParamId::LfoRate, 20.0f);
    e->setParam(ParamId::LfoWave, 3.0f);
    e->setParam(ParamId::LfoPitch, 1.0f);
    e->setParam(ParamId::LfoAmp, 0.5f);
    e->setParam(ParamId::LfoDelay, 0.05f);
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
    EXPECT_EQ(spec(oscParam(slot, OscField::Shape)).id, prefix + "shape");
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

namespace {

/// 11 whole cycles of A440, so a steady note has the same RMS in every window.
constexpr int kWholeCycles = 1200;

/// RMS of each `window`-sample stretch of the next `n` samples.
std::vector<float> windowRms(Engine& e, int n, int window) {
  std::vector<float> out;
  for (int done = 0; done < n; done += window) out.push_back(rms(e, window));
  return out;
}

/// The quietest window's RMS over the loudest's: 1 means steady.
float steadiness(const std::vector<float>& levels) {
  const auto [lo, hi] = std::minmax_element(levels.begin(), levels.end());
  return *lo / *hi;
}

int risingZeroCrossings(const std::vector<float>& x) {
  int count = 0;
  for (std::size_t i = 1; i < x.size(); ++i)
    if (x[i - 1] < 0.0f && x[i] >= 0.0f) ++count;
  return count;
}

}  // namespace

TEST(Engine, TheLfoDoesNothingUntilRouted) {
  Engine slow(kSampleRate), fast(kSampleRate);
  slow.setParam(ParamId::LfoRate, 0.1f);
  fast.setParam(ParamId::LfoRate, 20.0f);
  fast.setParam(ParamId::LfoWave, 3.0f);
  slow.noteOn(60);
  fast.noteOn(60);
  EXPECT_EQ(render(slow, 9600), render(fast, 9600));
}

TEST(Engine, LfoAmpDepthMakesTremolo) {
  Engine e(kSampleRate);
  e.setParam(ParamId::LfoWave, 3.0f);  // square: full level, then a dip
  e.setParam(ParamId::LfoRate, 5.0f);
  e.setParam(ParamId::LfoAmp, 0.9f);
  e.noteOn(69);
  render(e, 480);
  EXPECT_LT(steadiness(windowRms(e, 24000, kWholeCycles)), 0.2f);  // dips to a tenth

  Engine still(kSampleRate);
  still.noteOn(69);
  render(still, 480);
  EXPECT_GT(steadiness(windowRms(still, 24000, kWholeCycles)), 0.98f);
}

TEST(Engine, LfoPitchDepthMakesVibrato) {
  // A square LFO at 2 Hz holds the pitch a semitone up for a quarter of a
  // second, then a semitone down.
  Engine e(kSampleRate);
  e.setParam(oscParam(0, OscField::Wave), 0.0f);
  e.setParam(ParamId::LfoWave, 3.0f);
  e.setParam(ParamId::LfoRate, 2.0f);
  e.setParam(ParamId::LfoPitch, 1.0f);
  e.noteOn(69);
  const int up = risingZeroCrossings(render(e, 12000));
  const int down = risingZeroCrossings(render(e, 12000));
  EXPECT_NEAR(up, 440.0 * std::exp2(1.0 / 12.0) / 4.0, 2.0);
  EXPECT_NEAR(down, 440.0 * std::exp2(-1.0 / 12.0) / 4.0, 2.0);
}

TEST(Engine, LfoDelayFadesTheLfoIn) {
  Engine e(kSampleRate);
  e.setParam(ParamId::LfoWave, 3.0f);
  e.setParam(ParamId::LfoRate, 10.0f);
  e.setParam(ParamId::LfoAmp, 1.0f);
  e.setParam(ParamId::LfoDelay, 1.0f);
  e.noteOn(69);
  EXPECT_GT(steadiness(windowRms(e, 4800, kWholeCycles)), 0.85f);  // first 0.1 s: barely moves
  render(e, 48000);
  EXPECT_LT(steadiness(windowRms(e, 4800, kWholeCycles)), 0.1f);  // after the delay: full depth
}

TEST(Engine, KeySyncRestartsTheLfoOnANewPhrase) {
  // Two engines whose LFOs have run for different times play the same
  // note. With key sync they sound identical; without it, they don't.
  auto play = [](bool sync, int samplesBefore) {
    Engine e(kSampleRate);
    e.setParam(ParamId::LfoSync, sync ? 1.0f : 0.0f);
    e.setParam(ParamId::LfoRate, 3.0f);
    e.setParam(ParamId::LfoPitch, 2.0f);
    render(e, samplesBefore);
    e.noteOn(60);
    return render(e, 9600);
  };
  EXPECT_EQ(play(true, 3200), play(true, 6400));
  EXPECT_NE(play(false, 3200), play(false, 6400));
}

TEST(Engine, KeySyncLeavesAChordAlone) {
  // A second note while the first is held doesn't restart the LFO, so the
  // first note's vibrato carries on as if the second never came.
  auto play = [](bool second) {
    Engine e(kSampleRate);
    e.setParam(oscParam(0, OscField::Wave), 0.0f);
    e.setParam(ParamId::LfoSync, 1.0f);
    e.setParam(ParamId::LfoRate, 3.0f);
    e.setParam(ParamId::LfoPitch, 2.0f);
    e.noteOn(60);
    render(e, 6400);
    if (second) e.noteOn(72, 0.0f);  // held, but silent
    return render(e, 9600);
  };
  EXPECT_EQ(play(false), play(true));
}

TEST(ParamSpecs, ChoiceNamesCoverEveryValue) {
  EXPECT_EQ(spec(oscParam(0, OscField::Wave)).max + 1, static_cast<float>(kOscWaveNames.size()));
  EXPECT_EQ(spec(ParamId::LfoWave).max + 1, static_cast<float>(kLfoWaveNames.size()));
  EXPECT_EQ(kOscWaveNames[static_cast<int>(Waveform::Noise)], "Noise");
  EXPECT_EQ(kLfoWaveNames[static_cast<int>(LfoWave::Random)], "Random");
}

namespace {

/// Peak over RMS: about 1.41 for a sine, nearer 1 the more it is squared off.
float crestFactor(const std::vector<float>& x) {
  double sum = 0.0;
  for (float s : x) sum += static_cast<double>(s) * s;
  return peak(x) / static_cast<float>(std::sqrt(sum / static_cast<double>(x.size())));
}

/// A held note (or chord) after it settles, at `driveDb`.
std::vector<float> driven(float driveDb, std::initializer_list<int> notes, float wave) {
  Engine e(kSampleRate);
  e.setParam(oscParam(0, OscField::Wave), wave);
  e.setParam(ParamId::Drive, driveDb);
  for (int note : notes) e.noteOn(note);
  render(e, 4800);
  return render(e, 9600);
}

}  // namespace

TEST(Engine, DriveStartsClean) {
  EXPECT_EQ(spec(ParamId::Drive).defaultValue, 0.0f);
  EXPECT_NEAR(crestFactor(driven(0.0f, {69}, 0.0f)), std::sqrt(2.0f), 0.02f);  // still a sine
}

TEST(Engine, DriveSquaresOffTheWave) {
  EXPECT_LT(crestFactor(driven(12.0f, {69}, 0.0f)), 1.35f);
  EXPECT_LT(crestFactor(driven(24.0f, {69}, 0.0f)), 1.1f);  // nearly a square
}

TEST(Engine, DriveChangesTheToneMoreThanTheLevel) {
  // From clean to full drive, a note and a chord stay within 4 dB. (A
  // squared-off note is louder than a clean saw at the same peak, and a
  // chord saturates sooner, so no single makeup curve holds both closer.)
  for (auto notes : {std::initializer_list<int>{57}, std::initializer_list<int>{57, 60, 64, 67}}) {
    auto level = [&](float db) {
      const auto x = driven(db, notes, 1.0f);
      double sum = 0.0;
      for (float s : x) sum += static_cast<double>(s) * s;
      return 10.0 * std::log10(sum / static_cast<double>(x.size()));
    };
    const double reference = level(0.0f);
    for (float db : {6.0f, 12.0f, 18.0f, 24.0f}) {
      EXPECT_NEAR(level(db), reference, 4.0) << db << " dB drive, " << notes.size() << " notes";
    }
  }
}

TEST(Engine, DrivenOutputStaysInRange) {
  EXPECT_LE(peak(driven(24.0f, {48, 52, 55, 60, 64, 67, 72, 76}, 2.0f)), 1.0f);
}
