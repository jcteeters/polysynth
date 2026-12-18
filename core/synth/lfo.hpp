#pragma once

#include <cstdint>

namespace polysynth {

enum class LfoWave { Sine, Triangle, Saw, Square, Random };

/// The patch's low-frequency oscillator. There is one for the whole patch,
/// as on most classic polysynths, so every voice wobbles together; each
/// voice only scales it by its own fade-in (see Voice).
///
/// The engine advances it once per control chunk. Its output is in
/// [-1, 1]: the sine and triangle start at 0 and rise, the saw ramps up
/// from -1, the square starts high, and random holds a new value each
/// cycle (sample and hold).
class Lfo {
 public:
  void setSampleRate(double sampleRate) { sampleRate_ = sampleRate; }

  /// Back to the start of the cycle, with a new random value.
  void reset();

  /// Moves on `samples` at `hz` and returns the value there.
  float advance(int samples, double hz, LfoWave wave);

  [[nodiscard]] double phase() const { return phase_; }

 private:
  void nextRandom();

  double sampleRate_ = 48000.0;
  double phase_ = 0.0;
  float held_ = 0.0f;               // the random wave's current value
  std::uint32_t random_ = 0x9E3779B9u;  // xorshift32 state, never 0
};

}  // namespace polysynth
