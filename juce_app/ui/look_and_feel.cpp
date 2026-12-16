#include "ui/look_and_feel.hpp"

#include <algorithm>

#include "ui/palette.hpp"

namespace polysynth::app {

LookAndFeel::LookAndFeel() {
  using namespace palette;
  // window, widget and menu backgrounds, outline, text, fill, highlighted
  // text and fill, menu text
  setColourScheme({background, background, background, border, foreground, muted, background, foreground,
                   foreground});

  setColour(juce::ResizableWindow::backgroundColourId, background);
  setColour(juce::DocumentWindow::textColourId, foreground);
  setColour(juce::Label::textColourId, foreground);

  setColour(juce::TextButton::buttonColourId, background);
  setColour(juce::TextButton::buttonOnColourId, foreground);
  setColour(juce::TextButton::textColourOffId, foreground);
  setColour(juce::TextButton::textColourOnId, background);

  setColour(juce::Slider::trackColourId, foreground);
  setColour(juce::Slider::backgroundColourId, border);
  setColour(juce::Slider::thumbColourId, foreground);
  setColour(juce::Slider::textBoxTextColourId, muted);
  setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
  setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
  setColour(juce::Slider::textBoxHighlightColourId, border);

  setColour(juce::TextEditor::backgroundColourId, background);
  setColour(juce::TextEditor::textColourId, foreground);
  setColour(juce::TextEditor::outlineColourId, border);
  setColour(juce::TextEditor::focusedOutlineColourId, foreground);
  setColour(juce::CaretComponent::caretColourId, foreground);

  setColour(juce::PopupMenu::backgroundColourId, background);
  setColour(juce::PopupMenu::textColourId, foreground);
  setColour(juce::PopupMenu::highlightedBackgroundColourId, border);
  setColour(juce::PopupMenu::highlightedTextColourId, foreground);
  setColour(juce::ComboBox::backgroundColourId, background);
  setColour(juce::ComboBox::outlineColourId, border);
  setColour(juce::ComboBox::textColourId, foreground);
  setColour(juce::ComboBox::arrowColourId, muted);
}

void LookAndFeel::drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                                   float /*minSliderPos*/, float /*maxSliderPos*/, juce::Slider::SliderStyle style,
                                   juce::Slider& slider) {
  if (style != juce::Slider::LinearHorizontal) {
    LookAndFeel_V4::drawLinearSlider(g, x, y, width, height, sliderPos, 0.0f, 0.0f, style, slider);
    return;
  }
  const float centreY = static_cast<float>(y) + static_cast<float>(height) * 0.5f;
  const float left = static_cast<float>(x);
  const float right = static_cast<float>(x + width);
  const float thumb = 6.0f;

  g.setColour(palette::border);
  g.fillRoundedRectangle(left, centreY - 1.5f, right - left, 3.0f, 1.5f);
  g.setColour(slider.isEnabled() ? palette::foreground : palette::muted);
  g.fillRoundedRectangle(left, centreY - 1.5f, sliderPos - left, 3.0f, 1.5f);
  g.fillEllipse(sliderPos - thumb, centreY - thumb, thumb * 2.0f, thumb * 2.0f);

  if (slider.hasKeyboardFocus(false)) {
    g.drawEllipse(sliderPos - thumb - 3.0f, centreY - thumb - 3.0f, (thumb + 3.0f) * 2.0f, (thumb + 3.0f) * 2.0f,
                  1.0f);
  }
}

void LookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& button, const juce::Colour& /*background*/,
                                       bool highlighted, bool down) {
  const auto bounds = button.getLocalBounds().toFloat().reduced(0.5f);
  if (button.getToggleState()) {
    g.setColour(palette::foreground);
    g.fillRoundedRectangle(bounds, palette::controlRadius);
    return;
  }
  if (highlighted || down) {
    g.setColour(palette::border);
    g.fillRoundedRectangle(bounds, palette::controlRadius);
  }
  g.setColour(button.hasKeyboardFocus(false) ? palette::foreground : palette::border);
  g.drawRoundedRectangle(bounds, palette::controlRadius, 1.0f);
}

juce::Font LookAndFeel::getTextButtonFont(juce::TextButton& /*button*/, int buttonHeight) {
  return palette::font(std::min(14.0f, static_cast<float>(buttonHeight) * 0.5f));
}

}  // namespace polysynth::app
