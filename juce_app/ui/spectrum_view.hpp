#pragma once

#include "analysis/analyzer.hpp"
#include "ui/card.hpp"

namespace polysynth::app {

/// The log-frequency spectrum (30 Hz to 8 kHz, 80 dB tall) as a filled
/// curve, with octave gridlines at each A.
class SpectrumView final : public Card {
 public:
  SpectrumView() : Card("Spectrum") {}

  void setBands(const SpectrumBands& bands);
  void paint(juce::Graphics& g) override;

 private:
  SpectrumBands bands_{};
};

}  // namespace polysynth::app
