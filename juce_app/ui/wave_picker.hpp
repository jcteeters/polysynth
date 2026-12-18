#pragma once

#include <array>
#include <memory>
#include <string_view>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace polysynth::app {

/// A row of waveform switches for a choice parameter, one glyph each, with
/// the selected one filled white (the web page's WavePicker). Click a wave,
/// or use the left and right arrow keys.
class WavePicker final : public juce::Component {
 public:
  static constexpr int kCellWidth = 28;
  static constexpr int kHeight = 36;

  /// `names` are the choices in value order (kOscWaveNames, kLfoWaveNames).
  WavePicker(juce::RangedAudioParameter& parameter, const std::array<std::string_view, 5>& names);

  [[nodiscard]] int preferredWidth() const { return kCellWidth * static_cast<int>(names_.size()) + 4; }

  void paint(juce::Graphics& g) override;
  void mouseDown(const juce::MouseEvent& event) override;
  bool keyPressed(const juce::KeyPress& key) override;
  void focusGained(FocusChangeType) override { repaint(); }
  void focusLost(FocusChangeType) override { repaint(); }

 private:
  [[nodiscard]] juce::Rectangle<float> cell(int index) const;
  void choose(int index);

  std::array<std::string_view, 5> names_;
  int selected_ = 0;
  std::unique_ptr<juce::ParameterAttachment> attachment_;
};

/// One cycle of a waveform as a stroke inside `box`, matching the web
/// page's glyphs ("Sine", "Saw", "Square", "Triangle", "Noise", "Random").
juce::Path waveGlyph(std::string_view name, juce::Rectangle<float> box);

}  // namespace polysynth::app
