#include "detector.hpp"

#include <array>
#include <span>

namespace polysynth {

Detector::Detector(double sampleRate)
    : analyzer_(sampleRate), scopeHistory_(static_cast<std::size_t>(analyzer_.capacity())) {
  prepare(sampleRate);
}

void Detector::prepare(double sampleRate) {
  analyzer_.prepare(sampleRate);
  scope_.prepare(sampleRate);
}

const ScopeFrame& Detector::scopeFrame() {
  const int count = static_cast<int>(scopeHistory_.size());
  analyzer_.latest(scopeHistory_.data(), count);
  const DetectedNotes& notes = analyzer_.notes();
  std::array<float, kMaxNotes> noteHz{};
  for (int i = 0; i < notes.count; ++i) noteHz[static_cast<std::size_t>(i)] = notes.items[static_cast<std::size_t>(i)].hz;
  return scope_.update(scopeHistory_.data(), count, analyzer_.samplesSeen(),
                       std::span<const float>(noteHz.data(), static_cast<std::size_t>(notes.count)));
}

}  // namespace polysynth
