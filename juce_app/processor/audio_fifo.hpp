#pragma once

#include <algorithm>
#include <vector>

#include <juce_core/juce_core.h>

namespace polysynth::app {

/// A lock-free queue of samples with one writer (the audio thread) and one
/// reader (the analysis thread). juce::AbstractFifo only does the index
/// bookkeeping; the samples live in `buffer_`, allocated once.
class AudioFifo {
 public:
  explicit AudioFifo(int capacity) : fifo_(capacity), buffer_(static_cast<std::size_t>(capacity)) {}

  /// Not thread-safe: call only while neither side is running.
  void reset() noexcept { fifo_.reset(); }

  /// Audio thread. Drops whatever doesn't fit (the reader has fallen
  /// behind, so the oldest audio it hasn't read yet is still the most
  /// useful to it).
  void write(const float* in, int n) noexcept {
    int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
    fifo_.prepareToWrite(n, start1, size1, start2, size2);
    std::copy_n(in, size1, buffer_.data() + start1);
    std::copy_n(in + size1, size2, buffer_.data() + start2);
    fifo_.finishedWrite(size1 + size2);
  }

  /// Reader thread. Copies up to `maxCount` samples into `out` and returns
  /// how many.
  int read(float* out, int maxCount) noexcept {
    int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
    fifo_.prepareToRead(maxCount, start1, size1, start2, size2);
    std::copy_n(buffer_.data() + start1, size1, out);
    std::copy_n(buffer_.data() + start2, size2, out + size1);
    fifo_.finishedRead(size1 + size2);
    return size1 + size2;
  }

 private:
  juce::AbstractFifo fifo_;
  std::vector<float> buffer_;
};

}  // namespace polysynth::app
