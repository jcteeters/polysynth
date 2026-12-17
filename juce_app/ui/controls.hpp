#pragma once

#include <array>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>

#include "params.hpp"
#include "ui/card.hpp"
#include "ui/segmented.hpp"

namespace polysynth::app {

/// The synth's parameters: the waveform as a segmented control, then the
/// envelope (left column) and the filter, gain and voice count (right).
class Controls final : public Card {
 public:
  explicit Controls(juce::AudioProcessorValueTreeState& parameters);
  void resized() override;

 private:
  struct Row {
    ParamId id = ParamId::AmpAttack;
    juce::Label label;
    juce::Slider slider;
    std::unique_ptr<juce::SliderParameterAttachment> attachment;
  };

  Segmented waveform_;
  std::array<Row, 8> rows_;  // the amplifier envelope, filter, volume and voices
};

/// Slider text for a core parameter: "5 ms", "1.20 s", "4.0 kHz", "-9.0 dB".
juce::String formatValue(ParamId id, double value);

}  // namespace polysynth::app
