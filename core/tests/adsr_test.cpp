#include <gtest/gtest.h>

#include "synth/adsr.hpp"

using namespace polysynth;
using Stage = Adsr::Stage;

namespace {

constexpr double kSampleRate = 1000.0;  // 1 sample = 1 ms keeps the arithmetic readable

Adsr makeEnvelope(AdsrSettings s) {
  Adsr env;
  env.setSampleRate(kSampleRate);
  env.setSettings(s);
  return env;
}

void advance(Adsr& env, int samples) {
  for (int i = 0; i < samples; ++i) env.next();
}

}  // namespace

TEST(Adsr, IsSilentUntilANoteStarts) {
  Adsr env = makeEnvelope({});
  EXPECT_FALSE(env.active());
  EXPECT_EQ(env.next(), 0.0f);
}

TEST(Adsr, RunsAttackDecaySustainRelease) {
  Adsr env = makeEnvelope({.attack = 0.010f, .decay = 0.020f, .sustain = 0.5f, .release = 0.040f});
  env.noteOn();

  advance(env, 5);
  EXPECT_EQ(env.stage(), Stage::Attack);
  EXPECT_NEAR(env.level(), 0.5f, 1e-5f);  // halfway through a 10 ms attack

  advance(env, 5);
  EXPECT_NEAR(env.level(), 1.0f, 1e-5f);
  advance(env, 4);
  EXPECT_EQ(env.stage(), Stage::Decay);
  EXPECT_NEAR(env.level(), 0.8f, 1e-4f);  // decays at 1/20 per ms

  advance(env, 6);
  EXPECT_EQ(env.stage(), Stage::Sustain);
  EXPECT_FLOAT_EQ(env.level(), 0.5f);
  advance(env, 1000);
  EXPECT_FLOAT_EQ(env.level(), 0.5f);  // holds while the key is down

  env.noteOff();
  advance(env, 10);
  EXPECT_EQ(env.stage(), Stage::Release);
  EXPECT_NEAR(env.level(), 0.25f, 1e-4f);  // falls at 1/40 per ms
  advance(env, 11);
  EXPECT_FALSE(env.active());
  EXPECT_EQ(env.level(), 0.0f);
}

TEST(Adsr, ReleaseFallsAtAFixedRateFromAnyLevel) {
  Adsr env = makeEnvelope({.attack = 0.100f, .decay = 0.1f, .sustain = 1.0f, .release = 0.050f});
  env.noteOn();
  advance(env, 20);  // released during the attack, at 0.2
  env.noteOff();
  advance(env, 9);
  EXPECT_TRUE(env.active());
  advance(env, 2);  // 0.2 at 1/50 per ms: silent after 10 ms
  EXPECT_FALSE(env.active());
}

TEST(Adsr, RetriggerAttacksFromTheCurrentLevel) {
  Adsr env = makeEnvelope({.attack = 0.010f, .decay = 0.010f, .sustain = 0.6f, .release = 0.100f});
  env.noteOn();
  advance(env, 50);
  env.noteOff();
  advance(env, 10);
  const float before = env.level();
  env.noteOn();
  const float after = env.next();
  EXPECT_GT(after, before);              // rising again...
  EXPECT_LT(after - before, 0.11f);      // ...by one attack step, not a jump
}

TEST(Adsr, ChangingSustainWhileHeldGlides) {
  Adsr env = makeEnvelope({.attack = 0.001f, .decay = 0.010f, .sustain = 0.8f, .release = 0.1f});
  env.noteOn();
  advance(env, 50);
  env.setSettings({.attack = 0.001f, .decay = 0.010f, .sustain = 0.2f, .release = 0.1f});
  const float first = env.next();
  EXPECT_GT(first, 0.6f);  // one decay step, not a drop to 0.2
  advance(env, 20);
  EXPECT_FLOAT_EQ(env.level(), 0.2f);
}
