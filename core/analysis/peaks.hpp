#pragma once

#include <array>
#include <cstddef>

namespace polysynth {

struct Peak {
  float hz;
  float magnitude;
};

/// Up to this many peaks are kept per frame (the strongest).
inline constexpr int kMaxPeaks = 48;

struct Peaks {
  std::array<Peak, kMaxPeaks> items{};
  int count = 0;
};

struct PeakSettings {
  float minHz = 25.0f;           // just under A0 (27.5 Hz)
  float maxHz = 5000.0f;         // a little over C8 (4186 Hz)
  float floor = 0.002f;          // absolute magnitude floor (about -54 dBFS)
  float relativeFloor = 0.02f;   // ignore peaks 34 dB below the strongest
};

/// Local maxima of a magnitude spectrum (N/2 + 1 bins of an N-point FFT),
/// sorted by frequency.
///
/// Each peak's frequency is refined by fitting a parabola through the log
/// magnitudes of the peak bin and its two neighbours: a bin is ~6 Hz wide
/// at 8192 points, far too coarse for cents, and the vertex of the
/// parabola lands within a small fraction of a bin of the true frequency.
[[nodiscard]] Peaks findPeaks(const float* magnitudes, std::size_t binCount, double sampleRate,
                              const PeakSettings& settings = {});

}  // namespace polysynth
