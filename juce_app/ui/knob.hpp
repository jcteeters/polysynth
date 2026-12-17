#pragma once

#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "params.hpp"

namespace polysynth::app {

/// A rotary control for one core parameter, like the web page's Knob:
/// drag up or down to turn it, double-click to reset. The caption is the
/// parameter's short label and shows the value while the knob is hovered
/// or turned. With Caption::None (a row of knobs under column headings)
/// the value pops up beside the knob instead.
class Knob final : public juce::Component, private juce::Slider::Listener {
 public:
  enum class Caption { Label, None };

  /// Room a labelled knob needs; a captionless one is kNoCaptionSize square.
  static constexpr int kWidth = 56;
  static constexpr int kHeight = 60;
  static constexpr int kNoCaptionSize = 32;

  Knob(juce::AudioProcessorValueTreeState& parameters, ParamId id, Caption caption = Caption::Label);
  ~Knob() override;

  void paint(juce::Graphics& g) override;
  void resized() override;
  void mouseEnter(const juce::MouseEvent& event) override;
  void mouseExit(const juce::MouseEvent& event) override;

 private:
  void sliderValueChanged(juce::Slider* slider) override;
  void sliderDragStarted(juce::Slider* slider) override;
  void sliderDragEnded(juce::Slider* slider) override;

  ParamId id_;
  Caption caption_;
  juce::Slider slider_;
  std::unique_ptr<juce::SliderParameterAttachment> attachment_;
};

/// Value text for a core parameter, the same as the web page's:
/// "5 ms", "1.20 s", "4.0 kHz", "-9.0 dB", "+1", "+7 ct", "+2.5 oct".
juce::String formatValue(ParamId id, double value);

/// The label without its section: "Osc 2 Detune" -> "Detune", "Amp Attack" -> "Attack".
juce::String shortName(ParamId id);

}  // namespace polysynth::app
