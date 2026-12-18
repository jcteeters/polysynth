#pragma once

#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "params.hpp"

namespace polysynth::app {

/// A rotary control for one core parameter, like the web page's Knob:
/// drag up or down to turn it, double-click to reset. The caption above it
/// is the parameter's short label, and shows the value instead while the
/// knob is hovered, focused or turned. A disabled knob is dimmed.
class Knob final : public juce::Component, private juce::Slider::Listener {
 public:
  /// `dial` is the knob's diameter; the component needs preferredSize().
  Knob(juce::AudioProcessorValueTreeState& parameters, ParamId id, int dial = 40);
  ~Knob() override;

  /// Room for the caption and the dial: 56 x 58 for the default dial.
  [[nodiscard]] juce::Rectangle<int> preferredSize() const;

  void paint(juce::Graphics& g) override;
  void resized() override;
  void enablementChanged() override;
  void mouseEnter(const juce::MouseEvent& event) override;
  void mouseExit(const juce::MouseEvent& event) override;

 private:
  void sliderValueChanged(juce::Slider* slider) override;
  void sliderDragStarted(juce::Slider* slider) override;
  void sliderDragEnded(juce::Slider* slider) override;

  ParamId id_;
  int dial_;
  juce::Slider slider_;
  std::unique_ptr<juce::SliderParameterAttachment> attachment_;
};

/// Value text for a core parameter, the same as the web page's:
/// "5 ms", "1.20 s", "4.0 kHz", "0.50 Hz", "-9.0 dB", "+1", "+7 ct",
/// "+2.5 oct", "2.0 st". Ranges that cross zero show a sign; depths don't.
juce::String formatValue(ParamId id, double value);

/// The label without its section: "Osc 2 Detune" -> "Detune", "LFO Rate" -> "Rate".
juce::String shortName(ParamId id);

}  // namespace polysynth::app
