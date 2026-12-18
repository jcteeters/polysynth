#include <gtest/gtest.h>

#include <vector>

#include "synth/lfo.hpp"

using namespace polysynth;

namespace {

constexpr double kSampleRate = 48000.0;
constexpr int kChunk = 32;  // the engine's control chunk

/// One value per control chunk for `seconds`.
std::vector<float> run(LfoWave wave, double hz, double seconds) {
  Lfo lfo;
  lfo.setSampleRate(kSampleRate);
  lfo.reset();
  std::vector<float> out;
  for (int done = 0; done < seconds * kSampleRate; done += kChunk) out.push_back(lfo.advance(kChunk, hz, wave));
  return out;
}

}  // namespace

TEST(Lfo, RunsAtItsRate) {
  const auto square = run(LfoWave::Square, 5.0, 1.0);
  int rises = 0;
  for (std::size_t i = 1; i < square.size(); ++i)
    if (square[i - 1] < 0.0f && square[i] > 0.0f) ++rises;
  EXPECT_EQ(rises, 4);  // 5 cycles; the first starts high, so 4 rises
}

TEST(Lfo, EachWaveStartsWhereDocumented) {
  for (auto [wave, start] : {std::pair{LfoWave::Sine, 0.0f}, std::pair{LfoWave::Triangle, 0.0f},
                             std::pair{LfoWave::Saw, -1.0f}, std::pair{LfoWave::Square, 1.0f}}) {
    Lfo lfo;
    lfo.reset();
    EXPECT_NEAR(lfo.advance(0, 1.0, wave), start, 1e-6) << static_cast<int>(wave);
  }
}

TEST(Lfo, EveryWaveStaysInRange) {
  for (LfoWave wave : {LfoWave::Sine, LfoWave::Triangle, LfoWave::Saw, LfoWave::Square, LfoWave::Random})
    for (float v : run(wave, 7.3, 2.0)) {
      EXPECT_GE(v, -1.0f);
      EXPECT_LE(v, 1.0f);
    }
}

TEST(Lfo, RandomHoldsOneValueEachCycle) {
  // 1 Hz: a new value every second, held in between.
  const auto values = run(LfoWave::Random, 1.0, 3.0);
  const std::size_t perSecond = static_cast<std::size_t>(kSampleRate / kChunk);
  EXPECT_EQ(values[10], values[perSecond - 10]);
  EXPECT_NE(values[perSecond - 10], values[perSecond + 10]);
  EXPECT_NE(values[perSecond + 10], values[2 * perSecond + 10]);
}

TEST(Lfo, ResetGoesBackToTheStart) {
  Lfo lfo;
  lfo.reset();
  lfo.advance(1000, 3.0, LfoWave::Saw);
  EXPECT_GT(lfo.phase(), 0.0);
  lfo.reset();
  EXPECT_EQ(lfo.phase(), 0.0);
}
