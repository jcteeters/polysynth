#pragma once

#include "analysis/chords.hpp"
#include "ui/card.hpp"

namespace polysynth::app {

/// Twelve bars, C to B: how much of each pitch class is sounding. Bars
/// above the chord matcher's presence threshold are white, the rest grey,
/// so you can see which pitch classes the chord was matched from.
class ChromaView final : public Card {
 public:
  ChromaView() : Card("Chroma") {}

  void setChroma(const Chroma& chroma);
  void paint(juce::Graphics& g) override;

 private:
  Chroma chroma_{};
};

}  // namespace polysynth::app
