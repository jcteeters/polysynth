#pragma once

#include <array>
#include <memory>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>

#include "params.hpp"
#include "ui/card.hpp"
#include "ui/knob.hpp"
#include "ui/wave_picker.hpp"

namespace polysynth::app {

/// The "Add oscillator" slot: a dashed outline with a label.
class AddSlotButton final : public juce::Button {
 public:
  AddSlotButton() : juce::Button("Add oscillator") {}

 private:
  void paintButton(juce::Graphics& g, bool highlighted, bool down) override;
};

/// The synth's front panel, in signal-path order like a classic
/// polysynth (and the web page):
///
///   Oscillators                       | Filter      | Amp envelope | LFO   [Key sync]
///   1 [waves] oct detune shape level x | Filter env  | Master       | [waves] rate delay
///   [ + Add oscillator 1/4 ]           |             |              | pitch filter amp shape
///
/// Only switched-on oscillator slots show. "Add oscillator" switches the
/// next free slot on as a fresh saw; x switches one off.
class PatchPanel final : public Card,
                         private juce::AudioProcessorValueTreeState::Listener,
                         private juce::AsyncUpdater {
 public:
  explicit PatchPanel(juce::AudioProcessorValueTreeState& parameters);
  ~PatchPanel() override;

  /// The height that fits four oscillator rows.
  static constexpr int kPreferredHeight = 318;

  void paint(juce::Graphics& g) override;
  void resized() override;

 private:
  struct Slot {
    std::unique_ptr<WavePicker> wave;
    std::array<std::unique_ptr<Knob>, 4> knobs;  // octave, detune, shape, level
    juce::TextButton remove{juce::CharPointer_UTF8("\xc3\x97")};  // x
    int row = -1;  // position in the list, or -1 when off
  };
  struct Section {
    juce::String title;
    std::vector<std::unique_ptr<Knob>> knobs;
    juce::Rectangle<int> titleArea;
  };

  // Slot switches and waveforms can change from the host or a preset, on
  // any thread.
  void parameterChanged(const juce::String& parameterId, float newValue) override;
  void handleAsyncUpdate() override;

  [[nodiscard]] float value(ParamId id) const;
  void set(ParamId id, float value);
  void addOscillator();
  void updateSlots();
  void layOutKnobs(std::vector<std::unique_ptr<Knob>>& knobs, juce::Rectangle<int> row);

  juce::AudioProcessorValueTreeState& parameters_;
  std::array<Slot, kOscillators> slots_;
  AddSlotButton add_;
  int addRow_ = -1;
  // Filter, filter envelope, amp envelope, master, then the LFO's two rows.
  std::array<Section, 4> sections_;
  WavePicker lfoWave_;
  std::vector<std::unique_ptr<Knob>> lfoTiming_;  // rate, delay
  std::vector<std::unique_ptr<Knob>> lfoDepths_;  // pitch, filter, amp, shape
  juce::TextButton keySync_{"Key sync"};
  std::unique_ptr<juce::ButtonParameterAttachment> keySyncAttachment_;
  juce::Rectangle<int> oscillatorTitle_;
  juce::Rectangle<int> lfoTitle_;
};

}  // namespace polysynth::app
