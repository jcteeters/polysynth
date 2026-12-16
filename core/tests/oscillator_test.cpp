#include <gtest/gtest.h>

#include <cmath>
#include <complex>
#include <numbers>
#include <vector>

#include "synth/oscillator.hpp"

using namespace polysynth;

namespace {

constexpr double kSampleRate = 48000.0;

std::vector<float> render(Waveform w, double hz, int n) {
  Oscillator osc;
  osc.setFrequency(hz, kSampleRate);
  std::vector<float> out(static_cast<std::size_t>(n));
  for (auto& s : out) s = osc.next(w);
  return out;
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
