#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
#include <numbers>
#include <vector>

#include "synth/oscillator.hpp"

using namespace polysynth;

namespace {

constexpr double kSampleRate = 48000.0;

std::vector<float> render(Waveform w, double hz, int n, float shape = 0.0f, std::uint32_t seed = 1) {
  Oscillator osc;
  osc.seedNoise(seed);
  osc.setFrequency(hz, kSampleRate);
  std::vector<float> out(static_cast<std::size_t>(n));
  for (auto& s : out) s = osc.next(w, shape);
  return out;
}

double mean(const std::vector<float>& x) {
  double sum = 0.0;
  for (float s : x) sum += s;
  return sum / static_cast<double>(x.size());
}

double rms(const std::vector<float>& x) {
  double sum = 0.0;
  for (float s : x) sum += static_cast<double>(s) * s;
  return std::sqrt(sum / static_cast<double>(x.size()));
}

/// Correlation of each sample with the next: near 0 for white noise, near
/// 1 for a signal that changes slowly.
double lagOneCorrelation(const std::vector<float>& x) {
  double same = 0.0, next = 0.0;
  for (std::size_t i = 0; i + 1 < x.size(); ++i) {
    same += static_cast<double>(x[i]) * x[i];
    next += static_cast<double>(x[i]) * x[i + 1];
  }
  return next / same;
}

/// Power in each DFT bin, computed directly (O(n^2); fine for a test).
std::vector<double> powerSpectrum(const std::vector<float>& x) {
  const std::size_t n = x.size();
  std::vector<double> power(n / 2);
  for (std::size_t k = 0; k < n / 2; ++k) {
    std::complex<double> sum;
    for (std::size_t i = 0; i < n; ++i) {
      const double angle = -2.0 * std::numbers::pi * static_cast<double>(k * i % n) / static_cast<double>(n);
      sum += static_cast<double>(x[i]) * std::polar(1.0, angle);
    }
    power[k] = std::norm(sum);
  }
  return power;
}

/// Fraction of the power that is not at a harmonic of `fundamentalBin`.
/// The test tone repeats exactly within the window, so harmonics and their
/// aliases each land on a single bin and this separates them cleanly.
double aliasFraction(const std::vector<float>& x, std::size_t fundamentalBin) {
  const auto power = powerSpectrum(x);
  double total = 0.0, alias = 0.0;
  for (std::size_t k = 1; k < power.size(); ++k) {
    total += power[k];
    if (k % fundamentalBin != 0) alias += power[k];
  }
  return alias / total;
}

int risingZeroCrossings(const std::vector<float>& x) {
  int count = 0;
  for (std::size_t i = 1; i < x.size(); ++i)
    if (x[i - 1] < 0.0f && x[i] >= 0.0f) ++count;
  return count;
}

}  // namespace

TEST(PolyBlep, IsZeroAwayFromTheStep) {
  EXPECT_EQ(polyBlep(0.5, 0.01), 0.0);
  EXPECT_EQ(polyBlep(0.02, 0.01), 0.0);
  EXPECT_EQ(polyBlep(0.98, 0.01), 0.0);
}

TEST(PolyBlep, SpansTheStepContinuously) {
  // -1 just after the step and +1 just before it: it cancels a jump of 2.
  EXPECT_NEAR(polyBlep(0.0, 0.01), -1.0, 1e-12);
  EXPECT_NEAR(polyBlep(1.0 - 1e-12, 0.01), 1.0, 1e-9);
  EXPECT_NEAR(polyBlep(0.01 - 1e-12, 0.01), 0.0, 1e-9);
}

TEST(Oscillator, EveryWaveformStaysInRange) {
  for (Waveform w : {Waveform::Sine, Waveform::Saw, Waveform::Square, Waveform::Triangle}) {
    for (float s : render(w, 1234.5, 4800)) {
      EXPECT_LE(std::abs(s), 1.05f);  // PolyBLEP may overshoot slightly
    }
  }
}

TEST(Oscillator, PlaysTheRequestedFrequency) {
  // One second of 440 Hz has 440 rising zero crossings.
  EXPECT_NEAR(risingZeroCrossings(render(Waveform::Sine, 440.0, 48000)), 440, 1);
  EXPECT_NEAR(risingZeroCrossings(render(Waveform::Square, 440.0, 48000)), 440, 1);
}

TEST(Oscillator, PolyBlepSawAliasesFarLessThanNaive) {
  constexpr int n = 4096;
  constexpr std::size_t bin = 97;  // 97 whole cycles in the window: ~1137 Hz
  const double hz = static_cast<double>(bin) * kSampleRate / n;

  std::vector<float> naive(n);
  for (int i = 0; i < n; ++i) {
    const double t = std::fmod(static_cast<double>(i) * hz / kSampleRate, 1.0);
    naive[static_cast<std::size_t>(i)] = static_cast<float>(2.0 * t - 1.0);
  }
  const double naiveAlias = aliasFraction(naive, bin);
  const double blepAlias = aliasFraction(render(Waveform::Saw, hz, n), bin);

  EXPECT_GT(naiveAlias, 0.01);                 // the problem is real...
  EXPECT_LT(blepAlias, naiveAlias / 10.0);     // ...and PolyBLEP cuts it by more than 10 dB
}

TEST(Oscillator, PolyBlepSquareAliasesFarLessThanNaive) {
  constexpr int n = 4096;
  constexpr std::size_t bin = 97;
  const double hz = static_cast<double>(bin) * kSampleRate / n;

  std::vector<float> naive(n);
  for (int i = 0; i < n; ++i) {
    const double t = std::fmod(static_cast<double>(i) * hz / kSampleRate, 1.0);
    naive[static_cast<std::size_t>(i)] = t < 0.5 ? 1.0f : -1.0f;
  }
  EXPECT_LT(aliasFraction(render(Waveform::Square, hz, n), bin), aliasFraction(naive, bin) / 10.0);
}

TEST(Oscillator, ShapeZeroIsThePlainWave) {
  const auto sine = render(Waveform::Sine, 440.0, 480);
  const auto triangle = render(Waveform::Triangle, 440.0, 480);
  for (std::size_t i = 0; i < sine.size(); ++i) {
    const double t = std::fmod(static_cast<double>(i) * 440.0 / kSampleRate, 1.0);
    EXPECT_NEAR(sine[i], std::sin(2.0 * std::numbers::pi * t), 1e-5);
    EXPECT_NEAR(triangle[i], 1.0 - 4.0 * std::abs(t - 0.5), 1e-5);
  }
}

TEST(Oscillator, ShapedWavesKeepTheirPitch) {
  for (Waveform w : {Waveform::Sine, Waveform::Square, Waveform::Triangle}) {
    EXPECT_NEAR(risingZeroCrossings(render(w, 440.0, 48000, 0.8f)), 440, 1) << static_cast<int>(w);
  }
}

TEST(Oscillator, SawShapeAddsASawAnOctaveUp) {
  // At full shape the two saws make one saw at twice the pitch.
  EXPECT_NEAR(risingZeroCrossings(render(Waveform::Saw, 440.0, 48000, 1.0f)), 880, 1);
  for (float s : render(Waveform::Saw, 1234.5, 4800, 0.6f)) EXPECT_LE(std::abs(s), 1.05f);
}

TEST(Oscillator, SquareShapeNarrowsThePulse) {
  const auto pulse = render(Waveform::Square, 100.0, 48000, 1.0f);
  const auto high = std::count_if(pulse.begin(), pulse.end(), [](float s) { return s > 0.0f; });
  EXPECT_NEAR(static_cast<double>(high) / pulse.size(), 0.05, 0.005);  // 5% duty
  EXPECT_NEAR(mean(pulse), 0.0, 0.01);                                  // no offset
}

TEST(Oscillator, TriangleShapeMovesThePeakLater) {
  // 100 Hz: 480 samples a cycle. At full shape the peak is 95% of the way.
  const auto ramp = render(Waveform::Triangle, 100.0, 480, 1.0f);
  const auto peak = std::max_element(ramp.begin(), ramp.end()) - ramp.begin();
  EXPECT_NEAR(static_cast<double>(peak), 456.0, 1.0);
}

TEST(Oscillator, NoiseIsWhiteAndShapeDarkensItAtTheSameLevel) {
  const auto white = render(Waveform::Noise, 440.0, 48000);
  const auto dark = render(Waveform::Noise, 440.0, 48000, 1.0f);
  EXPECT_NEAR(mean(white), 0.0, 0.02);
  EXPECT_LT(std::abs(lagOneCorrelation(white)), 0.03);
  EXPECT_GT(lagOneCorrelation(dark), 0.9);
  EXPECT_NEAR(rms(white), 1.0 / std::sqrt(3.0), 0.01);  // uniform in [-1, 1]
  EXPECT_NEAR(rms(dark), rms(white), 0.2 * rms(white));
}

TEST(Oscillator, EachSeedGivesDifferentNoise) {
  EXPECT_EQ(render(Waveform::Noise, 440.0, 256, 0.0f, 3), render(Waveform::Noise, 440.0, 256, 0.0f, 3));
  EXPECT_NE(render(Waveform::Noise, 440.0, 256, 0.0f, 3), render(Waveform::Noise, 440.0, 256, 0.0f, 4));
}
