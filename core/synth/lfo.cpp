#include "synth/lfo.hpp"

#include <cmath>
#include <numbers>

namespace polysynth {

void Lfo::reset() {
  phase_ = 0.0;
  nextRandom();
}

void Lfo::nextRandom() {
  random_ ^= random_ << 13;
  random_ ^= random_ >> 17;
  random_ ^= random_ << 5;
  held_ = static_cast<float>(random_) * (2.0f / 4294967296.0f) - 1.0f;
}

float Lfo::advance(int samples, double hz, LfoWave wave) {
  phase_ += hz * samples / sampleRate_;
  if (phase_ >= 1.0) {
    phase_ -= std::floor(phase_);
    nextRandom();
  }
  const double t = phase_;
  switch (wave) {
    case LfoWave::Sine:
      return static_cast<float>(std::sin(2.0 * std::numbers::pi * t));
    case LfoWave::Triangle: {
      double u = t + 0.25;
      if (u >= 1.0) u -= 1.0;
      return static_cast<float>(1.0 - 4.0 * std::abs(u - 0.5));
    }
    case LfoWave::Saw:
      return static_cast<float>(2.0 * t - 1.0);
    case LfoWave::Square:
      return t < 0.5 ? 1.0f : -1.0f;
    case LfoWave::Random:
      return held_;
  }
  return 0.0f;
}

}  // namespace polysynth
