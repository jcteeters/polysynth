#pragma once

#include "analysis/chords.hpp"
#include "ui/card.hpp"

namespace polysynth::app {

/// The large chord name ("C/E", "Am7", a single note, or a dash) with its
/// quality and inversion spelled out underneath.
class ChordReadout final : public Card {
 public:
  ChordReadout() : Card("Chord") {}

  void setResult(const Chord& chord, const Label& readout);
  void paint(juce::Graphics& g) override;

 private:
  juce::String name_ = juce::String::fromUTF8("\xe2\x80\x94");
  juce::String detail_;
};

/// "major, first inversion"; empty if the chord isn't valid.
juce::String describeChord(const Chord& chord);

}  // namespace polysynth::app
