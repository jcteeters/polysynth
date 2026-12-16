#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <complex>
#include <numbers>
#include <random>
#include <vector>

#include "analysis/fft.hpp"
#include "analysis/spectrum.hpp"

using namespace polysynth;

namespace {

/// The definition, computed directly in double precision.
std::vector<std::complex<double>> naiveDft(const std::vector<std::complex<float>>& x) {
  const std::size_t n = x.size();
  std::vector<std::complex<double>> out(n);
  for (std::size_t k = 0; k < n; ++k)
    for (std::size_t i = 0; i < n; ++i) {
      const double angle = -2.0 * std::numbers::pi * static_cast<double>(k * i % n) / static_cast<double>(n);
      out[k] += std::complex<double>(x[i]) * std::polar(1.0, angle);
    }
  return out;
}

std::vector<std::complex<float>> randomSignal(std::size_t n, unsigned seed) {
  std::mt19937 rng(seed);
  std::uniform_real_distribution<float> dist(-1.0f, 1.0f);
  std::vector<std::complex<float>> x(n);
  for (auto& v : x) v = {dist(rng), dist(rng)};
  return x;
}

}  // namespace

TEST(Fft, RejectsSizesThatAreNotPowersOfTwo) {
  EXPECT_THROW(Fft(0), std::invalid_argument);
  EXPECT_THROW(Fft(12), std::invalid_argument);
  EXPECT_NO_THROW(Fft(1));
}

TEST(Fft, MatchesANaiveDftAtEverySize) {
  for (std::size_t n = 1; n <= 1024; n *= 2) {
    auto x = randomSignal(n, static_cast<unsigned>(n));
    const auto expected = naiveDft(x);
    Fft(n).forward(x.data());
    double worst = 0.0;
    for (std::size_t k = 0; k < n; ++k) worst = std::max(worst, std::abs(std::complex<double>(x[k]) - expected[k]));
    // Float rounding grows roughly with log2(n); values here reach ~sqrt(n).
    EXPECT_LT(worst, 1e-4 * std::sqrt(static_cast<double>(n)) * (1.0 + std::log2(static_cast<double>(n))))
        << "size " << n;
  }
}

TEST(Fft, PreservesEnergy) {
  // Parseval: sum |x|^2 = sum |X|^2 / N.
  auto x = randomSignal(4096, 7);
  double timeEnergy = 0.0;
  for (auto v : x) timeEnergy += std::norm(std::complex<double>(v));
  Fft(4096).forward(x.data());
  double freqEnergy = 0.0;
  for (auto v : x) freqEnergy += std::norm(std::complex<double>(v));
  EXPECT_NEAR(freqEnergy / 4096.0, timeEnergy, timeEnergy * 1e-5);
}

TEST(HannWindow, IsZeroAtTheStartAndAveragesOneHalf) {
  std::vector<float> w(1024);
  hannWindow(w.data(), w.size());
  EXPECT_EQ(w[0], 0.0f);
  EXPECT_NEAR(w[512], 1.0f, 1e-6f);
  double sum = 0.0;
  for (float v : w) sum += v;
  EXPECT_NEAR(sum / 1024.0, 0.5, 1e-6);
  for (std::size_t i = 1; i < 512; ++i) EXPECT_NEAR(w[i], w[1024 - i], 1e-6f);  // symmetric
}

TEST(Spectrum, ASineReadsItsAmplitudeInItsBin) {
  constexpr std::size_t n = 4096;
  Spectrum s(n, 1);  // no padding: the sine sits exactly on bin 200
  std::vector<float> frame(n);
  for (std::size_t i = 0; i < n; ++i)
    frame[i] = 0.6f * static_cast<float>(std::sin(2.0 * std::numbers::pi * 200.0 * static_cast<double>(i) / n));
  s.compute(frame.data());
  const auto& m = s.magnitudes();
  ASSERT_EQ(m.size(), n / 2 + 1);
  const auto peak = std::max_element(m.begin(), m.end()) - m.begin();
  EXPECT_EQ(peak, 200);
  EXPECT_NEAR(m[200], 0.6f, 1e-3f);
  EXPECT_LT(m[210], 1e-4f);  // Hann sidelobes fall away fast
}

TEST(Spectrum, ZeroPaddingSamplesTheSameSpectrumMoreFinely) {
  constexpr std::size_t n = 1024;
  std::vector<float> frame(n);
  for (std::size_t i = 0; i < n; ++i)
    frame[i] = 0.5f * static_cast<float>(std::sin(2.0 * std::numbers::pi * 40.0 * static_cast<double>(i) / n));
  Spectrum plain(n, 1), padded(n, 2);
  plain.compute(frame.data());
  padded.compute(frame.data());
  ASSERT_EQ(padded.binCount(), 2 * n / 2 + 1);
  for (std::size_t k = 0; k < plain.binCount(); ++k)  // every other padded bin is an original bin
    EXPECT_NEAR(padded.magnitudes()[2 * k], plain.magnitudes()[k], 1e-4f) << "bin " << k;
}
