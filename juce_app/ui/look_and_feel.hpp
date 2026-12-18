#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace polysynth::app {

/// Black background, white text, grey borders: the site's dark theme.
/// Sliders are a thin track with a white fill and thumb; knobs are a grey
/// arc with a white value arc and pointer; buttons are rounded outlines
/// that fill white when selected.
class LookAndFeel final : public juce::LookAndFeel_V4 {
 public:
  LookAndFeel();

  void drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height, float sliderPos, float minSliderPos,
                        float maxSliderPos, juce::Slider::SliderStyle style, juce::Slider& slider) override;

  void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height, float sliderPos, float startAngle,
                        float endAngle, juce::Slider& slider) override;

  void drawButtonBackground(juce::Graphics& g, juce::Button& button, const juce::Colour& backgroundColour,
                            bool highlighted, bool down) override;
  juce::Font getTextButtonFont(juce::TextButton& button, int buttonHeight) override;
};

}  // namespace polysynth::app
