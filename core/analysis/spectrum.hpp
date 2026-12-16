#pragma once

#include <complex>
#include <cstddef>
#include <vector>

#include "analysis/fft.hpp"

namespace polysynth {

/// Periodic Hann window of length n: w[i] = 0.5 - 0.5 cos(2*pi*i/n).
/// Tapering the frame to zero at both ends stops a tone that doesn't fit
/// the frame exactly from smearing across the whole spectrum.
void hannWindow(float* out, std::size_t n);

/// Windowed, zero-padded magnitude spectrum of a fixed-size frame.
///
/// The frame is windowed and then padded with zeros to `zeroPad` times its
/// length before the FFT. Padding adds no resolution (that comes from the
/// frame length) but samples the spectrum more finely, which makes the
/// interpolated peak frequencies more accurate, especially for low notes.
///
/// Buffers are allocated once in the constructor; `compute` allocates
/// nothing. Magnitudes are scaled so a sine of amplitude A reads A at its
/// peak.
class Spectrum {
 public:
  explicit Spectrum(std::size_t frameSize, std::size_t zeroPad = 2);

  [[nodiscard]] std::size_t frameSize() const { return window_.size(); }
  [[nodiscard]] std::size_t fftSize() const { return fft_.size(); }
  [[nodiscard]] std::size_t binCount() const { return magnitudes_.size(); }  // fftSize/2 + 1

  /// Windows `frameSize()` samples, transforms them, and stores magnitudes.
  void compute(const float* frame);

  [[nodiscard]] const std::vector<float>& magnitudes() const { return magnitudes_; }

 private:
  Fft fft_;
  std::vector<float> window_;
  std::vector<std::complex<float>> buffer_;
  std::vector<float> magnitudes_;
  float scale_;
};

}  // namespace polysynth
