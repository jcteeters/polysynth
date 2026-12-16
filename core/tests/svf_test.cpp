#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <numbers>

#include "synth/svf.hpp"

using namespace polysynth;

namespace {

constexpr double kSampleRate = 48000.0;
constexpr float kButterworth = 0.0939510f;  // resonance giving Q = 1/sqrt(2)

/// Steady-state gain of the filter for a sine at `hz`, in dB.
double gainDb(float cutoff, float resonance, double hz) {
  Svf f;
  f.setSampleRate(kSampleRate);
  f.setCutoff(cutoff, resonance);
  double peak = 0.0;
  for (int i = 0; i < 48000; ++i) {
    const float x = static_cast<float>(std::sin(2.0 * std::numbers::pi * hz * i / kSampleRate));
    const float y = f.process(x);
    if (i > 24000) peak = std::max(peak, static_cast<double>(std::abs(y)));  // after it settles
  }
  return 20.0 * std::log10(peak);
}

}  // namespace

TEST(Svf, ResonanceMapsToQ) {
  EXPECT_FLOAT_EQ(resonanceToQ(0.0f), 0.5f);
  EXPECT_FLOAT_EQ(resonanceToQ(1.0f), 20.0f);
  EXPECT_NEAR(resonanceToQ(kButterworth), 1.0f / std::sqrt(2.0f), 1e-3f);
}

TEST(Svf, PassesLowFrequenciesUnchanged) {
  EXPECT_NEAR(gainDb(2000.0f, kButterworth, 50.0), 0.0, 0.05);
}

TEST(Svf, IsThreeDbDownAtTheCutoff) {
  EXPECT_NEAR(gainDb(1000.0f, kButterworth, 1000.0), -3.01, 0.1);
}

TEST(Svf, FallsTwelveDbPerOctave) {
  // Measured well below Nyquist: the trapezoidal design has a zero at
  // Nyquist, so close to it the filter falls faster than an analog one.
  const double threeOctaves = gainDb(100.0f, kButterworth, 800.0);
  const double fourOctaves = gainDb(100.0f, kButterworth, 1600.0);
  EXPECT_NEAR(threeOctaves - fourOctaves, 12.0, 0.2);
}

TEST(Svf, ResonancePeaksAtTheCutoff) {
  // At the cutoff the gain equals Q: 20 is about +26 dB.
  EXPECT_NEAR(gainDb(1000.0f, 1.0f, 1000.0), 26.0, 0.2);
}

TEST(Svf, StaysStableWhileTheCutoffSweepsAtFullResonance) {
  Svf f;
  f.setSampleRate(kSampleRate);
  float peak = 0.0f;
  for (int i = 0; i < 96000; ++i) {
    // Sweep 50 Hz to 20 kHz and back, five times a second.
    const double sweep = 0.5 + 0.5 * std::sin(2.0 * std::numbers::pi * 5.0 * i / kSampleRate);
    f.setCutoff(static_cast<float>(50.0 * std::pow(400.0, sweep)), 1.0f);
    const float x = (i / 24) % 2 == 0 ? 1.0f : -1.0f;  // 1 kHz square
    peak = std::max(peak, std::abs(f.process(x)));
  }
  EXPECT_TRUE(std::isfinite(peak));
  EXPECT_LT(peak, 40.0f);
}
