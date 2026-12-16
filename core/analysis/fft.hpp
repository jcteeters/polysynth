#pragma once

#include <complex>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace polysynth {

/// Iterative radix-2 Cooley-Tukey FFT for one power-of-two size.
///
/// The constructor precomputes the twiddle factors and the bit-reversal
/// permutation; `forward` then runs in place and allocates nothing, so it
/// is safe to call from the audio thread.
class Fft {
 public:
  explicit Fft(std::size_t size);

  [[nodiscard]] std::size_t size() const { return size_; }

  /// X[k] = sum over n of x[n] * e^(-2*pi*i*k*n/N), in place.
  void forward(std::complex<float>* data) const;

 private:
  std::size_t size_;
  std::vector<std::complex<float>> twiddles_;  // e^(-2*pi*i*k/N) for k < N/2
  std::vector<std::uint32_t> bitReversed_;     // index permutation
};

[[nodiscard]] constexpr bool isPowerOfTwo(std::size_t n) { return n != 0 && (n & (n - 1)) == 0; }

}  // namespace polysynth
