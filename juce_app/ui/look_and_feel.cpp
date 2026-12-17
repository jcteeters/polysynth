#include "ui/look_and_feel.hpp"

#include <algorithm>
#include <cmath>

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

void LookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                                   float startAngle, float endAngle, juce::Slider& slider) {
  // The same drawing as the web page's Knob, scaled from its 40-unit box.
  const auto box = juce::Rectangle<int>(x, y, width, height).toFloat();
  const float scale = juce::jmin(box.getWidth(), box.getHeight()) / 40.0f;
  const auto centre = box.getCentre();
  const float arcRadius = 17.0f * scale;
  const float angle = startAngle + sliderPos * (endAngle - startAngle);

  // Ranges that cross zero fill from zero, so the centre reads as "none".
  float from = startAngle;
  if (slider.getMinimum() < 0.0 && slider.getMaximum() > 0.0) {
    from = startAngle + static_cast<float>(slider.valueToProportionOfLength(0.0)) * (endAngle - startAngle);
  }

  const juce::PathStrokeType stroke(3.0f * scale, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
  juce::Path track;
  track.addCentredArc(centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, endAngle, true);
  g.setColour(palette::border);
  g.strokePath(track, stroke);

  if (std::abs(angle - from) > 0.001f) {
    juce::Path value;
    value.addCentredArc(centre.x, centre.y, arcRadius, arcRadius, 0.0f, juce::jmin(from, angle), juce::jmax(from, angle),
                        true);
    g.setColour(slider.isEnabled() ? palette::foreground : palette::muted);
    g.strokePath(value, stroke);
  }

  const float bodyRadius = 12.0f * scale;
  g.setColour(palette::background);
  g.fillEllipse(juce::Rectangle<float>(bodyRadius * 2.0f, bodyRadius * 2.0f).withCentre(centre));
  g.setColour(slider.hasKeyboardFocus(false) ? palette::foreground : palette::border);
  g.drawEllipse(juce::Rectangle<float>(bodyRadius * 2.0f, bodyRadius * 2.0f).withCentre(centre), 2.0f * scale);

  const auto tip = centre.getPointOnCircumference(9.0f * scale, angle);
  g.setColour(palette::foreground);
  g.drawLine(juce::Line<float>(centre, tip), 2.0f * scale);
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
