#include "scope/scope.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace polysynth {

namespace {
constexpr float kTargetHeight = 0.9f;
constexpr float kMaxGain = 100.0f;  // 40 dB: enough for a quiet microphone
constexpr float kSilence = 1e-4f;
constexpr int kMaxRepeat = 10;
constexpr double kRepeatTolerance = 0.12;  // cycles
}  // namespace

float sampleAt(const float* x, double index) {
  const auto i = static_cast<std::size_t>(index);
  const auto frac = static_cast<float>(index - static_cast<double>(i));
  return x[i] + frac * (x[i + 1] - x[i]);
}

int repeatMultiple(std::span<const float> noteHz) {
  if (noteHz.empty() || noteHz[0] <= 0.0f) return 1;
  for (int d = 1; d <= kMaxRepeat; ++d) {
    bool repeats = true;
    for (float hz : noteHz) {
      const double cycles = static_cast<double>(hz) / noteHz[0] * d;
      repeats = repeats && std::abs(cycles - std::round(cycles)) < kRepeatTolerance;
    }
    if (repeats) return d;
  }
  return 1;
}

int risingCrossings(const float* x, int first, int latest, float hysteresis, int lookBack, std::span<double> out) {
  int found = 0;
  for (int i = latest; i > first && found < static_cast<int>(out.size()); --i) {
    if (!(x[i] < 0.0f && x[i + 1] >= 0.0f)) continue;
    for (int j = i; j >= 0 && j > i - lookBack; --j) {  // may look back before `first`
      if (x[j] <= -hysteresis) {
        out[static_cast<std::size_t>(found++)] = i + static_cast<double>(x[i] / (x[i] - x[i + 1]));
        break;
      }
      if (x[j] > hysteresis) break;
    }
  }
  return found;
}

void Scope::prepare(double sampleRate) {
  sampleRate_ = sampleRate;
  frame_ = {};
  hasPrevious_ = false;
  hasTrigger_ = false;
}

double Scope::pitchTrigger(const float* history, int latestStart, double firstPosition, double period, int repeat) {
  // Band-pass (RBJ constant-peak, Q 6) the stretch ending at the latest
  // usable start, so its crossings mark the lowest note's cycle and not the
  // notes above it. The early part lets the filter settle; the last
  // `repeat + 2` periods are searched.
  constexpr double kQ = 6.0;
  const int settle = static_cast<int>(4.0 * kQ * period / 3.14159);  // ~4 time constants
  const int span = std::min({kTriggerSpan, latestStart + 1, settle + static_cast<int>((repeat + 2) * period)});
  if (span < static_cast<int>(3.0 * period)) return -1.0;
  const int offset = latestStart + 1 - span;
  const double w = 2.0 * std::numbers::pi / period;
  const double alpha = std::sin(w) / (2.0 * kQ);
  const double a0 = 1.0 + alpha;
  const auto b0 = static_cast<float>(alpha / a0);
  const auto a1 = static_cast<float>(-2.0 * std::cos(w) / a0);
  const auto a2 = static_cast<float>((1.0 - alpha) / a0);
  float x1 = 0.0f, x2 = 0.0f, y1 = 0.0f, y2 = 0.0f;
  float peak = 0.0f;
  for (int i = 0; i < span; ++i) {
    const float x0 = history[offset + i];
    const float y0 = b0 * (x0 - x2) - a1 * y1 - a2 * y2;
    x2 = x1;
    x1 = x0;
    y2 = y1;
    y1 = y0;
    filtered_[static_cast<std::size_t>(i)] = y0;
    if (i >= span / 2) peak = std::max(peak, std::abs(y0));
  }

  std::array<double, kMaxRepeat + 3> crossings{};
  const int first = std::max(0, span - static_cast<int>((repeat + 2) * period) - 2);
  const int found = risingCrossings(filtered_.data(), first, span - 2, 0.05f * peak, static_cast<int>(period), crossings);
  const double base = firstPosition + offset;  // absolute position of filtered_[0]

  if (!hasTrigger_) {
    if (found == 0) return -1.0;
    lastTrigger_ = base + crossings[0];
    hasTrigger_ = true;
    return offset + crossings[0];
  }

  // Locked: step a whole number of repeats from the last trigger (the
  // newest that still fits), then pull gently toward the nearest crossing
  // so measurement error in the period can't build up. Like a PLL.
  const double repeatLength = repeat * period;
  const double latest = firstPosition + latestStart;
  double predicted = lastTrigger_ + std::floor((latest - lastTrigger_) / repeatLength) * repeatLength;
  double nearest = period;
  for (int c = 0; c < found; ++c) {
    const double error = base + crossings[static_cast<std::size_t>(c)] - predicted;
    if (std::abs(error) < std::abs(nearest)) nearest = error;
  }
  if (std::abs(nearest) < 0.3 * period) predicted += 0.2 * nearest;
  if (predicted < firstPosition || predicted > latest) {  // lost: start over
    hasTrigger_ = false;
    return -1.0;
  }
  lastTrigger_ = predicted;
  return predicted - firstPosition;
}

const ScopeFrame& Scope::update(const float* history, int count, std::uint64_t endPosition,
                                std::span<const float> noteHz) {
  const float fundamentalHz = noteHz.empty() ? 0.0f : noteHz[0];

  // 1. How much time to show.
  double length = settings_.windowSeconds * sampleRate_;
  float periods = 0.0f;
  const double period = fundamentalHz > 0.0f ? sampleRate_ / fundamentalHz : 0.0;
  if (settings_.lockToPitch && period > 0.0) {
    periods = static_cast<float>(std::clamp(std::round(length / period), 1.0, 64.0));
    length = periods * period;
  }
  length = std::min(length, static_cast<double>(count) / 2.0);
  if (length < 2.0) return frame_;
  const bool lengthChanged = std::abs(length - previousLength_) > 0.02 * length;
  previousLength_ = length;
  if (std::abs(fundamentalHz - lockedHz_) > 0.01f * fundamentalHz) hasTrigger_ = false;  // new pitch
  lockedHz_ = fundamentalHz;

  // 2. Trigger.
  const int latestStart = count - static_cast<int>(std::ceil(length)) - 2;
  const double firstPosition = static_cast<double>(endPosition) - count;  // absolute index of history[0]
  double start = period > 0.0 ? pitchTrigger(history, latestStart, firstPosition, period, repeatMultiple(noteHz)) : -1.0;
  if (start < 0.0) {
    hasTrigger_ = false;
    float peak = 0.0f;
    const int searchFrom = std::max(0, latestStart - static_cast<int>(length));
    for (int i = searchFrom; i < count; ++i) peak = std::max(peak, std::abs(history[i]));
    std::array<double, 1> latest{};
    if (risingCrossings(history, searchFrom, latestStart, 0.05f * peak, static_cast<int>(length), latest) > 0)
      start = latest[0];
    else
      start = std::max(0, latestStart);  // nothing to trigger on: free-run
  }

  // 3. Auto-gain toward 90% height: fast when louder, slow when quieter.
  float windowPeak = 0.0f;
  for (int p = 0; p < kScopePoints; ++p)
    windowPeak = std::max(windowPeak, std::abs(sampleAt(history, start + length * p / (kScopePoints - 1))));
  if (windowPeak > kSilence) {
    const float target = std::min(kTargetHeight / windowPeak, kMaxGain);
    const float rate = target < frame_.gain ? 0.5f : 0.1f;
    frame_.gain = hasPrevious_ ? frame_.gain + rate * (target - frame_.gain) : target;
  }

  // 4. Resample into the frame, blended with the previous one.
  const float keep = hasPrevious_ && !lengthChanged ? settings_.smoothing : 0.0f;
  for (int p = 0; p < kScopePoints; ++p) {
    const float value = sampleAt(history, start + length * p / (kScopePoints - 1)) * frame_.gain;
    float& out = frame_.samples[static_cast<std::size_t>(p)];
    out = keep * out + (1.0f - keep) * value;
  }
  frame_.windowSeconds = static_cast<float>(length / sampleRate_);
  frame_.periods = periods;
  hasPrevious_ = true;
  return frame_;
}

}  // namespace polysynth
