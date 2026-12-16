#include "analysis/peaks.hpp"

#include <algorithm>
#include <cmath>

namespace polysynth {

Peaks findPeaks(const float* magnitudes, std::size_t binCount, double sampleRate, const PeakSettings& settings) {
  Peaks peaks;
  if (binCount < 3) return peaks;
  const double fftSize = 2.0 * static_cast<double>(binCount - 1);
  const double binHz = sampleRate / fftSize;

  const auto firstBin = std::max<std::size_t>(1, static_cast<std::size_t>(settings.minHz / binHz));
  const auto lastBin = std::min(binCount - 2, static_cast<std::size_t>(settings.maxHz / binHz) + 1);

  float strongest = 0.0f;
  for (std::size_t k = firstBin; k <= lastBin; ++k) strongest = std::max(strongest, magnitudes[k]);
  const float threshold = std::max(settings.floor, strongest * settings.relativeFloor);

  for (std::size_t k = firstBin; k <= lastBin; ++k) {
    const float m = magnitudes[k];
    if (m < threshold || m <= magnitudes[k - 1] || m < magnitudes[k + 1]) continue;

    // Parabola through the log magnitudes at bins k-1, k, k+1; its vertex is the peak.
    const double a = std::log(std::max(magnitudes[k - 1], 1e-12f));
    const double b = std::log(m);
    const double c = std::log(std::max(magnitudes[k + 1], 1e-12f));
    const double denominator = a - 2.0 * b + c;
    const double offset = denominator < 0.0 ? 0.5 * (a - c) / denominator : 0.0;  // in bins, |offset| <= 0.5
    const double hz = (static_cast<double>(k) + offset) * binHz;
    const double peakLog = b - 0.25 * (a - c) * offset;

    const Peak peak{static_cast<float>(hz), static_cast<float>(std::exp(peakLog))};
    if (peaks.count < kMaxPeaks) {
      peaks.items[static_cast<std::size_t>(peaks.count++)] = peak;
    } else {
      // Full: replace the weakest if this one is stronger.
      auto weakest = std::min_element(peaks.items.begin(), peaks.items.end(),
                                      [](const Peak& x, const Peak& y) { return x.magnitude < y.magnitude; });
      if (weakest->magnitude < peak.magnitude) *weakest = peak;
    }
  }
  std::sort(peaks.items.begin(), peaks.items.begin() + peaks.count,
            [](const Peak& x, const Peak& y) { return x.hz < y.hz; });
  return peaks;
}

}  // namespace polysynth
