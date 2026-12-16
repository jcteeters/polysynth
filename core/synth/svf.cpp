#include "synth/svf.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace polysynth {

float resonanceToQ(float resonance) {
  return 0.5f * std::pow(40.0f, std::clamp(resonance, 0.0f, 1.0f));
}

void Svf::setSampleRate(double sampleRate) {
  sampleRate_ = sampleRate;
  cutoff_ = -1.0f;  // force a recompute
  reset();
}

void Svf::setCutoff(float hz, float resonance) {
  if (hz == cutoff_ && resonance == resonance_) return;
  cutoff_ = hz;
  resonance_ = resonance;
  const double fc = std::clamp(static_cast<double>(hz), 20.0, 0.45 * sampleRate_);
  const double g = std::tan(std::numbers::pi * fc / sampleRate_);
  const double k = 1.0 / resonanceToQ(resonance);
  const double a1 = 1.0 / (1.0 + g * (g + k));
  a1_ = static_cast<float>(a1);
  a2_ = static_cast<float>(g * a1);
  a3_ = static_cast<float>(g * g * a1);
}

void Svf::reset() { ic1_ = ic2_ = 0.0f; }

float Svf::process(float input) {
  const float v3 = input - ic2_;
  const float v1 = a1_ * ic1_ + a2_ * v3;  // band-pass
  const float v2 = ic2_ + a2_ * ic1_ + a3_ * v3;  // low-pass
  ic1_ = 2.0f * v1 - ic1_;
  ic2_ = 2.0f * v2 - ic2_;
  return v2;
}

}  // namespace polysynth
