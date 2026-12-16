#pragma once

#include <functional>

#include "scope/scope.hpp"
#include "ui/card.hpp"

namespace polysynth::app {

/// The oscilloscope: a grid, a centre line and the latest ScopeFrame, with
/// a time/div zoom, pitch lock and freeze in the header.
class ScopeView final : public Card {
 public:
  ScopeView();

  /// Ignored while frozen.
  void setFrame(const ScopeFrame& frame);

  /// Called when the zoom or lock changes.
  std::function<void(const ScopeSettings&)> onSettingsChanged;

  void paint(juce::Graphics& g) override;
  void resized() override;

 private:
  void settingsChanged();
  [[nodiscard]] juce::Rectangle<float> screen() const;

  ScopeFrame frame_;
  juce::Slider timePerDivision_;
  juce::TextButton lock_{"Lock"};
  juce::TextButton freeze_{"Freeze"};
};

}  // namespace polysynth::app
