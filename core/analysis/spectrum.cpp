#include "analysis/spectrum.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace polysynth {

void hannWindow(float* out, std::size_t n) {
  for (std::size_t i = 0; i < n; ++i) {
    const double phase = 2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(n);
    out[i] = static_cast<float>(0.5 - 0.5 * std::cos(phase));
  }
}

Spectrum::Spectrum(std::size_t frameSize, std::size_t zeroPad)
    : fft_(frameSize * zeroPad),
      window_(frameSize),
      buffer_(frameSize * zeroPad),
      magnitudes_(frameSize * zeroPad / 2 + 1),
      // A sine of amplitude A puts A*N/2 into its bin, times the Hann
      // window's average of 0.5.
      scale_(4.0f / static_cast<float>(frameSize)) {
  hannWindow(window_.data(), frameSize);
}

void Spectrum::compute(const float* frame) {
  for (std::size_t i = 0; i < window_.size(); ++i) buffer_[i] = {frame[i] * window_[i], 0.0f};
  std::fill(buffer_.begin() + static_cast<std::ptrdiff_t>(window_.size()), buffer_.end(), std::complex<float>{});
  fft_.forward(buffer_.data());
  for (std::size_t k = 0; k < magnitudes_.size(); ++k) magnitudes_[k] = std::abs(buffer_[k]) * scale_;
}

}  // namespace polysynth
