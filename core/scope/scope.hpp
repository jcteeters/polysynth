#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace polysynth {

/// Points per scope frame; both UIs draw exactly this many.
inline constexpr int kScopePoints = 512;

struct ScopeFrame {
  std::array<float, kScopePoints> samples{};  // gain applied, roughly [-1, 1]
  float gain = 1.0f;                          // auto-gain in use (for a "x4" readout)
  float windowSeconds = 0.0f;                 // time shown across the frame
  float periods = 0.0f;                       // whole periods shown when locked, else 0
};

struct ScopeSettings {
  float windowSeconds = 0.02f;  // time across the screen (the time/div zoom)
  bool lockToPitch = true;      // snap the window to whole periods of the fundamental
  float smoothing = 0.3f;       // weight of the previous frame, 0 = none
};

/// Turns the latest audio into a steady oscilloscope frame.
///
/// 1. Window: `windowSeconds`, or with a detected pitch the nearest whole
///    number of periods of the lowest note, so the trace starts and ends at
///    the same point of its cycle.
/// 2. Trigger: a rising zero crossing, located to a fraction of a sample,
///    with hysteresis against noise.
///    - With no pitch, the latest crossing that leaves room for the window.
///    - With a pitch, crossings are found on a copy band-passed at the
///      lowest note. A band-pass has no phase shift at its centre, so they
///      mark the same point of that note's cycle however many times the
///      full waveform crosses zero.
///    - A chord's shape only repeats every few periods of its lowest note
///      (a major triad is close to 4:5:6, so every 4). The scope finds that
///      repeat from the detected notes. Once locked, it steps the trigger a
///      whole number of repeats from the last frame's, using absolute sample
///      positions, then nudges it 20% toward the nearest band-passed
///      crossing, like a phase-locked loop. Otherwise the chord's shape
///      jumps whenever the time between frames isn't a whole number of
///      repeats.
/// 3. Auto-gain: scales the trace toward 90% of full height, quickly when
///    the signal gets louder and slowly when it gets quieter.
/// 4. Light smoothing against the previous frame.
///
/// Its one buffer is allocated in the constructor; update() allocates nothing.
class Scope {
 public:
  Scope() : filtered_(kTriggerSpan) {}
  void prepare(double sampleRate);
  void setSettings(const ScopeSettings& settings) { settings_ = settings; }
  [[nodiscard]] const ScopeSettings& settings() const { return settings_; }

  /// Builds the next frame.
  /// - `history`: the latest `count` samples, oldest first.
  /// - `endPosition`: absolute index of the sample after the newest one
  ///   (a running count of samples seen), so frames can line up.
  /// - `noteHz`: detected note frequencies, lowest first (may be empty).
  const ScopeFrame& update(const float* history, int count, std::uint64_t endPosition,
                           std::span<const float> noteHz);
  [[nodiscard]] const ScopeFrame& frame() const { return frame_; }

 private:
  static constexpr int kTriggerSpan = 16384;  // most samples band-passed per frame

  double pitchTrigger(const float* history, int latestStart, double firstPosition, double period, int repeat);

  double sampleRate_ = 48000.0;
  ScopeSettings settings_;
  ScopeFrame frame_;
  std::vector<float> filtered_;  // band-passed copy for the trigger
  bool hasPrevious_ = false;
  double previousLength_ = 0.0;
  bool hasTrigger_ = false;    // lastTrigger_ is valid for lockedHz_
  double lastTrigger_ = 0.0;   // absolute sample position
  float lockedHz_ = 0.0f;
};

/// Linear interpolation into `x` at a fractional index.
[[nodiscard]] float sampleAt(const float* x, double index);

/// Smallest number of periods of the lowest note (1-10) after which every
/// note is back within 0.12 of a cycle of where it started; 1 if none.
[[nodiscard]] int repeatMultiple(std::span<const float> noteHz);

/// Rising zero crossings in x[first..latest], newest first, written to
/// `out` (at most out.size()). A crossing counts only if the signal came
/// up from below -hysteresis within `lookBack` samples, which may reach
/// before `first` (x must be valid from index 0). Returns the count.
int risingCrossings(const float* x, int first, int latest, float hysteresis, int lookBack, std::span<double> out);

}  // namespace polysynth
