#pragma once

#include <cstdint>

namespace polysynth {

enum class Waveform { Sine, Saw, Square, Triangle, Noise };

/// PolyBLEP correction for a unit upward step at phase 0.
/// t is the phase in [0, 1), dt the phase increment per sample. Non-zero
/// only within one sample of the step, where it rounds the corner off.
double polyBlep(double t, double dt);

/// A band-limited oscillator.
///
/// A naive saw or square jumps instantly, which has harmonics far above
/// Nyquist; sampled, they fold back as inharmonic aliases. PolyBLEP smooths
/// each jump over two samples, which removes most of that energy cheaply.
/// The sine and triangle have no jumps, so they are generated directly.
///
/// `shape` (0 to 1) bends each waveform; at 0 every waveform is the plain
/// one:
/// - sine: phase distortion squeezes the rise, brightening it toward a saw;
/// - saw: mixes in a second saw half a cycle later, up to an octave-up saw;
/// - square: narrows the pulse from 50% to 5%;
/// - triangle: moves the peak from the middle toward the end (a ramp);
/// - noise: darkens white noise with a one-pole low-pass, keeping its level.
class Oscillator {
 public:
  void setFrequency(double hz, double sampleRate);
  void resetPhase(double phase = 0.0);
  [[nodiscard]] double phase() const { return phase_; }

  /// Starts the noise generator from `seed`, so every voice's noise differs
  /// but a render is still repeatable.
  void seedNoise(std::uint32_t seed);

  /// The next sample, in [-1, 1] apart from small PolyBLEP overshoots, a
  /// narrow pulse (its offset is removed, so it swings further below 0)
  /// and dark noise.
  float next(Waveform waveform, float shape = 0.0f);

 private:
  double phase_ = 0.0;      // position in the cycle, [0, 1)
  double increment_ = 0.0;  // cycles per sample
  std::uint32_t noise_ = 1;  // xorshift32 state, never 0
  float noiseLow_ = 0.0f;    // the noise low-pass's state
};

}  // namespace polysynth
