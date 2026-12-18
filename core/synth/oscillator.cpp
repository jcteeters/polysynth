#include "synth/oscillator.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace polysynth {

namespace {

double wrap(double t) { return t >= 1.0 ? t - 1.0 : t; }

/// A PolyBLEP saw ramping -1 to 1 over the cycle.
double saw(double t, double dt) { return 2.0 * t - 1.0 - polyBlep(t, dt); }

}  // namespace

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

void Oscillator::seedNoise(std::uint32_t seed) {
  noise_ = seed * 2654435761u;  // spread nearby seeds apart
  if (noise_ == 0) noise_ = 1;
  noiseLow_ = 0.0f;
}

float Oscillator::next(Waveform waveform, float shape) {
  const double t = phase_;
  const double dt = increment_;
  const double s = std::clamp(static_cast<double>(shape), 0.0, 1.0);
  double value = 0.0;
  switch (waveform) {
    case Waveform::Sine: {
      // Phase distortion: the half cycle from trough to peak takes `d` of
      // the period instead of half. Written as -cos from the trough, the
      // slope is zero at both joins, so the bent wave stays smooth.
      const double d = 0.5 - 0.45 * s;
      const double u = wrap(t + 0.25);
      const double bent = u < d ? 0.5 * u / d : 0.5 + 0.5 * (u - d) / (1.0 - d);
      value = -std::cos(2.0 * std::numbers::pi * bent);
      break;
    }
    case Waveform::Saw:
      // The second saw's ramps fill the gaps of the first, so the sum's
      // peak stays at 1; at full shape it is a saw an octave up.
      value = saw(t, dt) + s * saw(wrap(t + 0.5), dt);
      break;
    case Waveform::Square: {
      // Up at phase 0, down at `duty`; the offset is removed, so a narrow
      // pulse doesn't push the filter off centre.
      const double duty = 0.5 - 0.45 * s;
      value = (t < duty ? 1.0 : -1.0) + polyBlep(t, dt) - polyBlep(wrap(t + 1.0 - duty), dt) - (2.0 * duty - 1.0);
      break;
    }
    case Waveform::Triangle: {
      const double top = 0.5 + 0.45 * s;
      value = t < top ? -1.0 + 2.0 * t / top : 1.0 - 2.0 * (t - top) / (1.0 - top);
      break;
    }
    case Waveform::Noise: {
      noise_ ^= noise_ << 13;
      noise_ ^= noise_ >> 17;
      noise_ ^= noise_ << 5;
      const float white = static_cast<float>(noise_) * (2.0f / 4294967296.0f) - 1.0f;
      // A one-pole low-pass at a = 1 leaves white noise; it scales the
      // power by a / (2 - a), which the gain puts back.
      const float a = 1.0f - 0.98f * static_cast<float>(s);
      noiseLow_ += a * (white - noiseLow_);
      value = noiseLow_ * std::sqrt((2.0f - a) / a);
      break;
    }
  }
  phase_ += dt;
  if (phase_ >= 1.0) phase_ -= 1.0;
  return static_cast<float>(value);
}

}  // namespace polysynth
