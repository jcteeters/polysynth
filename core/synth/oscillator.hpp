#pragma once

namespace polysynth {

enum class Waveform { Sine, Saw, Square, Triangle };

/// PolyBLEP correction for a unit upward step at phase 0.
/// t is the phase in [0, 1), dt the phase increment per sample. Non-zero
/// only within one sample of the step, where it rounds the corner off.
double polyBlep(double t, double dt);

/// A band-limited oscillator.
///
/// A naive saw or square jumps instantly, which has harmonics far above
/// Nyquist; sampled, they fold back as inharmonic aliases. PolyBLEP smooths
/// each jump over two samples, which removes most of that energy cheaply.
/// The triangle has no jumps and its harmonics fall off at 12 dB/octave,
/// so it is generated directly.
class Oscillator {
 public:
  void setFrequency(double hz, double sampleRate);
  void resetPhase(double phase = 0.0);
  [[nodiscard]] double phase() const { return phase_; }

  /// The next sample in [-1, 1].
  float next(Waveform waveform);

 private:
  double phase_ = 0.0;      // position in the cycle, [0, 1)
  double increment_ = 0.0;  // cycles per sample
};

}  // namespace polysynth
