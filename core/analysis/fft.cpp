#include "analysis/fft.hpp"

#include <cmath>
#include <numbers>
#include <stdexcept>
#include <utility>

namespace polysynth {

Fft::Fft(std::size_t size) : size_(size) {
  if (!isPowerOfTwo(size)) throw std::invalid_argument("FFT size must be a power of two");

  twiddles_.resize(size / 2);
  for (std::size_t k = 0; k < size / 2; ++k) {
    const double angle = -2.0 * std::numbers::pi * static_cast<double>(k) / static_cast<double>(size);
    twiddles_[k] = {static_cast<float>(std::cos(angle)), static_cast<float>(std::sin(angle))};
  }

  int bits = 0;
  while ((std::size_t{1} << bits) < size) ++bits;
  bitReversed_.resize(size);
  for (std::size_t i = 0; i < size; ++i) {
    std::uint32_t reversed = 0;
    for (int b = 0; b < bits; ++b)
      if (i & (std::size_t{1} << b)) reversed |= std::uint32_t{1} << (bits - 1 - b);
    bitReversed_[i] = reversed;
  }
}

void Fft::forward(std::complex<float>* data) const {
  // Reorder so each butterfly pass can combine neighbouring halves.
  for (std::size_t i = 0; i < size_; ++i) {
    const std::size_t j = bitReversed_[i];
    if (i < j) std::swap(data[i], data[j]);
  }

  // log2(N) passes. Each merges pairs of length-`half` DFTs into DFTs of
  // length 2*half: X[k] = E[k] + W^k O[k], X[k + half] = E[k] - W^k O[k].
  for (std::size_t half = 1; half < size_; half *= 2) {
    const std::size_t stride = size_ / (2 * half);  // twiddle step for this pass
    for (std::size_t start = 0; start < size_; start += 2 * half) {
      for (std::size_t k = 0; k < half; ++k) {
        const std::complex<float> odd = twiddles_[k * stride] * data[start + k + half];
        const std::complex<float> even = data[start + k];
        data[start + k] = even + odd;
        data[start + k + half] = even - odd;
      }
    }
  }
}

}  // namespace polysynth
