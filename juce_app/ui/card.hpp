#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace polysynth::app {

/// A rounded, grey-bordered panel with a small muted title, like the
/// site's Card. Subclasses lay out and draw inside content().
class Card : public juce::Component {
 public:
  explicit Card(juce::String title) : title_(std::move(title)) {}

  void paint(juce::Graphics& g) override;

 protected:
  /// The area inside the padding, below the title.
  [[nodiscard]] juce::Rectangle<int> content() const;
  /// The title row, right of the title text: room for small controls.
  [[nodiscard]] juce::Rectangle<int> headerSpace() const;

 private:
  juce::String title_;
};

}  // namespace polysynth::app
