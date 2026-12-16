#include "synth/oscillator.hpp"

#include <cmath>
#include <numbers>

namespace polysynth {

double polyBlep(double t, double dt) {
  if (dt <= 0.0) return 0.0;
  if (t < dt) {  // just after the step
    t /= dt;
    return t + t - t * t - 1.0;
  }
  if (t > 1.0 - dt) {  // just before the step
    t = (t - 1.0) / dt;
    return t * t + t + t + 1.0;
  }
  return 0.0;
}

void Oscillator::setFrequency(double hz, double sampleRate) { increment_ = hz / sampleRate; }

void Oscillator::resetPhase(double phase) { phase_ = phase - std::floor(phase); }

float Oscillator::next(Waveform waveform) {
  const double t = phase_;
  const double dt = increment_;
  double value = 0.0;
  switch (waveform) {
    case Waveform::Sine:
      value = std::sin(2.0 * std::numbers::pi * t);
      break;
    case Waveform::Saw:
      // Ramps -1 to 1, then drops by 2 at the wrap.
      value = 2.0 * t - 1.0 - polyBlep(t, dt);
      break;
    case Waveform::Square: {
      // Steps up at phase 0 and down at phase 0.5.
      double half = t + 0.5;
      if (half >= 1.0) half -= 1.0;
      value = (t < 0.5 ? 1.0 : -1.0) + polyBlep(t, dt) - polyBlep(half, dt);
      break;
    }
    case Waveform::Triangle:
      value = 1.0 - 4.0 * std::abs(t - 0.5);
      break;
  }
  phase_ += dt;
  if (phase_ >= 1.0) phase_ -= 1.0;
  return static_cast<float>(value);
}

}  // namespace polysynth
