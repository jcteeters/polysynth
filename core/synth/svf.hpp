#pragma once

namespace polysynth {

/// Low-pass state-variable filter (Andrew Simper's trapezoidal "TPT" form).
///
/// It stays stable while the cutoff moves, even at high resonance, which a
/// textbook biquad doesn't guarantee. Resonance 0 is a gentle Q of 0.5,
/// 1 is a sharp Q of 20.
class Svf {
 public:
  void setSampleRate(double sampleRate);
  void setCutoff(float hz, float resonance);
  void reset();

  float process(float input);

 private:
  double sampleRate_ = 48000.0;
  float cutoff_ = -1.0f, resonance_ = -1.0f;  // last settings, to skip recomputing
  float a1_ = 0.0f, a2_ = 0.0f, a3_ = 0.0f;   // coefficients
  float ic1_ = 0.0f, ic2_ = 0.0f;             // integrator states
};

/// Q for a resonance setting in [0, 1]: 0.5 to 20 on a log scale.
float resonanceToQ(float resonance);

}  // namespace polysynth
