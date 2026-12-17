#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <vector>

#include "engine.hpp"
#include "scope/scope.hpp"
#include "signals.hpp"
#include "synth/voice.hpp"

using namespace polysynth;
using namespace polysynth::test;

namespace {

constexpr int kHistory = 16384;
constexpr int kFrameAdvance = 800;  // 60 frames a second at 48 kHz

std::vector<float> sine(double hz, double amplitude, int n) {
  std::vector<float> out(static_cast<std::size_t>(n));
  for (int i = 0; i < n; ++i)
    out[static_cast<std::size_t>(i)] =
        static_cast<float>(amplitude * std::sin(2.0 * std::numbers::pi * hz * i / kSampleRate + 1.0));
  return out;
}

/// The synth playing `notes` long enough for `frames` scope frames. The
/// filter is set to 4 kHz: an unfiltered saw's edge lands on a different
/// sub-sample position each frame, which these tests don't measure.
std::vector<float> synth(std::initializer_list<int> notes, int frames, Waveform waveform = Waveform::Saw) {
  Engine e(kSampleRate);
  e.setParam(oscParam(0, OscField::Wave), static_cast<float>(waveform));
  e.setParam(ParamId::Cutoff, 4000.0f);
  for (int n : notes) e.noteOn(n, 0.8f);
  std::vector<float> out(static_cast<std::size_t>(kHistory + frames * kFrameAdvance));
  e.process(out.data(), static_cast<int>(out.size()));
  return out;
}

struct FrameChange {
  float worst = 0.0f;  // largest change of any point
  float rms = 0.0f;    // largest RMS change of a whole frame
  float meanRms = 0.0f;
};

/// Runs a scope over `signal` at 60 frames/s, each frame seeing the latest
/// kHistory samples, and measures how much consecutive frames differ
/// (ignoring the first few while it settles).
FrameChange frameChange(const std::vector<float>& signal, std::vector<float> noteHz, int frames = 40) {
  Scope scope;
  scope.prepare(kSampleRate);
  ScopeFrame previous;
  FrameChange change;
  double rmsSum = 0.0;
  for (int f = 0; f < frames; ++f) {
    const int end = kHistory + f * kFrameAdvance;
    const ScopeFrame& frame =
        scope.update(signal.data() + end - kHistory, kHistory, static_cast<std::uint64_t>(end), noteHz);
    if (f >= 5) {
      double sum = 0.0;
      for (int p = 0; p < kScopePoints; ++p) {
        const float d = std::abs(frame.samples[static_cast<std::size_t>(p)] - previous.samples[static_cast<std::size_t>(p)]);
        change.worst = std::max(change.worst, d);
        sum += d * d;
      }
      const double rms = std::sqrt(sum / kScopePoints);
      change.rms = std::max(change.rms, static_cast<float>(rms));
      rmsSum += rms;
    }
    previous = frame;
  }
  change.meanRms = static_cast<float>(rmsSum / (frames - 5));
  return change;
}

float hz(int midi) { return static_cast<float>(midiToHz(midi)); }

float framePeak(const ScopeFrame& frame) {
  float peak = 0.0f;
  for (float s : frame.samples) peak = std::max(peak, std::abs(s));
  return peak;
}

}  // namespace

TEST(Scope, StartsOnARisingZeroCrossing) {
  Scope scope;
  scope.prepare(kSampleRate);
  const auto x = sine(440.0, 0.5, kHistory);
  const ScopeFrame& frame = scope.update(x.data(), kHistory, kHistory, {});
  EXPECT_NEAR(frame.samples[0], 0.0f, 0.02f);
  EXPECT_GT(frame.samples[4], frame.samples[0]);
}

TEST(Scope, LocksToAWholeNumberOfPeriods) {
  Scope scope;
  scope.prepare(kSampleRate);
  const auto x = sine(220.0, 0.5, kHistory);
  const std::vector<float> notes{220.0f};
  const ScopeFrame& frame = scope.update(x.data(), kHistory, kHistory, notes);
  EXPECT_EQ(frame.periods, 4.0f);  // 20 ms of 220 Hz is 4.4 periods: 4
  EXPECT_NEAR(frame.windowSeconds, 4.0f / 220.0f, 1e-6f);
  EXPECT_NEAR(frame.samples.front(), 0.0f, 0.02f);
  EXPECT_NEAR(frame.samples.back(), frame.samples.front(), 0.02f);  // ends where it started
}

TEST(Scope, FindsHowOftenAChordRepeats) {
  const std::vector<float> single{hz(60)}, major{hz(60), hz(64), hz(67)}, minor{hz(57), hz(60), hz(64)};
  const std::vector<float> fifth{hz(60), hz(67)}, octave{hz(48), hz(60)};
  EXPECT_EQ(repeatMultiple(single), 1);
  EXPECT_EQ(repeatMultiple(octave), 1);
  EXPECT_EQ(repeatMultiple(fifth), 2);  // 2:3
  EXPECT_EQ(repeatMultiple(major), 4);  // ~4:5:6
  EXPECT_EQ(repeatMultiple(minor), 10);  // ~10:12:15
}

TEST(Scope, HoldsStillForASteadyTone) {
  // Frames 800 samples apart see a different slice of the waveform; the
  // trigger has to line them up.
  const auto tone = sine(261.6, 0.5, kHistory + 40 * kFrameAdvance);
  EXPECT_LT(frameChange(tone, {261.6f}).worst, 0.01f);
  EXPECT_LT(frameChange(tone, {}).worst, 0.01f);  // no pitch: plain zero-crossing trigger
  EXPECT_LT(frameChange(synth({57}, 40), {hz(57)}).worst, 0.05f);  // a saw from the synth
}

TEST(Scope, HoldsStillForAJustIntonedChord) {
  // An exact 4:5:6 chord repeats every 4 periods of its root.
  const int n = kHistory + 40 * kFrameAdvance;
  const auto chord = mix({sine(200.0, 0.3, n), sine(250.0, 0.3, n), sine(300.0, 0.3, n)});
  EXPECT_LT(frameChange(chord, {200.0f, 250.0f, 300.0f}).worst, 0.02f);
}

TEST(Scope, KeepsAnEqualTemperedChordSteady) {
  // An equal-tempered chord never repeats exactly: E4 runs 1.26 cycles per
  // C4 cycle, so after 4 periods of C it is 0.04 of a cycle further on and
  // the shape slowly changes. That drift is all that should be left;
  // hopping to a different crossing changes a frame by 0.3-0.5.
  const auto chord = synth({60, 64, 67}, 120, Waveform::Sine);
  const FrameChange locked = frameChange(chord, {hz(60), hz(64), hz(67)}, 120);
  const FrameChange rootOnly = frameChange(chord, {hz(60)}, 120);  // ignoring the chord's repeat
  EXPECT_LT(locked.rms, 0.16f);
  EXPECT_LT(locked.meanRms, rootOnly.meanRms / 2.0f);
}

TEST(Scope, AutoGainMakesQuietAndLoudSignalsTheSameHeight) {
  for (double amplitude : {0.01, 0.9}) {
    Scope scope;
    scope.prepare(kSampleRate);
    const auto x = sine(330.0, amplitude, kHistory + 20 * kFrameAdvance);
    const std::vector<float> notes{330.0f};
    for (int f = 0; f < 20; ++f)
      scope.update(x.data() + f * kFrameAdvance, kHistory, static_cast<std::uint64_t>(kHistory + f * kFrameAdvance), notes);
    EXPECT_NEAR(framePeak(scope.frame()), 0.9f, 0.03f) << "amplitude " << amplitude;
  }
}

TEST(Scope, SilenceIsAFlatLine) {
  Scope scope;
  scope.prepare(kSampleRate);
  const std::vector<float> silence(kHistory, 0.0f);
  const ScopeFrame& frame = scope.update(silence.data(), kHistory, kHistory, {});
  EXPECT_EQ(framePeak(frame), 0.0f);
  EXPECT_TRUE(std::isfinite(frame.gain));
}

TEST(Scope, EngineBuildsFramesFromWhatItAnalysed) {
  Engine e(kSampleRate);
  e.noteOn(69);
  float block[128];
  for (int i = 0; i < 200; ++i) {
    e.process(block, 128);
    e.analyze(block, 128);
  }
  const ScopeFrame& frame = e.getScopeFrame();
  EXPECT_EQ(frame.periods, 9.0f);  // locked to A4: 20 ms is 8.8 periods
  EXPECT_GT(framePeak(frame), 0.5f);
}
