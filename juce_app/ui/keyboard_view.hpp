#pragma once

#include <bitset>

#include <juce_audio_utils/juce_audio_utils.h>

namespace polysynth::app {

/// A clickable keyboard (C2 to C7) that shows two things at once, in greys
/// only:
/// - played keys (MIDI or mouse) are filled white;
/// - detected notes get an outline ring and a dot.
/// So a key that is both played and detected is white with a dark ring,
/// and a missed or extra detection stands out.
class KeyboardView final : public juce::MidiKeyboardComponent {
 public:
  explicit KeyboardView(juce::MidiKeyboardState& keyboardState);

  void setDetected(const std::bitset<128>& notes);
  void resized() override;

 private:
  void drawWhiteNote(int midiNoteNumber, juce::Graphics& g, juce::Rectangle<float> area, bool isDown, bool isOver,
                     juce::Colour lineColour, juce::Colour textColour) override;
  void drawBlackNote(int midiNoteNumber, juce::Graphics& g, juce::Rectangle<float> area, bool isDown, bool isOver,
                     juce::Colour noteFillColour) override;
  void drawDetected(juce::Graphics& g, juce::Rectangle<float> key, bool isDown) const;

  std::bitset<128> detected_;
};

}  // namespace polysynth::app
