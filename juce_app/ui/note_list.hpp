#pragma once

#include "analysis/notes.hpp"
#include "ui/card.hpp"

namespace polysynth::app {

/// One row per detected note, lowest first: name, measured frequency and
/// how far it is from equal temperament in cents.
class NoteList final : public Card {
 public:
  NoteList() : Card("Notes") {}

  void setNotes(const DetectedNotes& notes);
  void paint(juce::Graphics& g) override;

 private:
  DetectedNotes notes_;
};

}  // namespace polysynth::app
