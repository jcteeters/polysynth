#pragma once

#include <array>
#include <memory>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>

#include "params.hpp"
#include "ui/card.hpp"
#include "ui/knob.hpp"

namespace polysynth::app {

/// The synth's front panel, in signal-path order like a classic
/// polysynth (and the web page):
///
///   Oscillators [+ Add]          | Filter         Master
///   1 [Saw]  oct  detune  level x | Filter env     Amp env
///
/// Only switched-on oscillator slots show. "Add oscillator" switches the
/// first free slot on with the chosen waveform; x switches one off.
class PatchPanel final : public Card,
                         private juce::AudioProcessorValueTreeState::Listener,
                         private juce::AsyncUpdater {
 public:
  explicit PatchPanel(juce::AudioProcessorValueTreeState& parameters);
  ~PatchPanel() override;

  void paint(juce::Graphics& g) override;
  void resized() override;

 private:
  struct Slot {
    juce::ComboBox wave;
    std::unique_ptr<juce::ComboBoxParameterAttachment> waveAttachment;
    std::array<std::unique_ptr<Knob>, 3> knobs;  // octave, detune, level
    juce::TextButton remove{juce::CharPointer_UTF8("\xc3\x97")};  // x
    int row = -1;  // position in the list, or -1 when off
  };
  struct Section {
    juce::String title;
    std::vector<std::unique_ptr<Knob>> knobs;
    juce::Rectangle<int> titleArea;
  };

  // Slot switches can change from the host or a preset, on any thread.
  void parameterChanged(const juce::String& parameterId, float newValue) override;
  void handleAsyncUpdate() override;

  [[nodiscard]] float value(ParamId id) const;
  void set(ParamId id, float value);
  void addOscillator(int waveform);
  void updateSlots();

  juce::AudioProcessorValueTreeState& parameters_;
  std::array<Slot, kOscillators> slots_;
  juce::ComboBox add_;
  std::array<Section, 4> sections_;  // filter, master, filter envelope, amp envelope
  juce::Rectangle<int> oscillatorTitle_;
  juce::Rectangle<int> columnHeadings_;
};

}  // namespace polysynth::app
