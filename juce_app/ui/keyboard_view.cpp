#include "ui/keyboard_view.hpp"

#include "analysis/pitch.hpp"
#include "ui/palette.hpp"

namespace polysynth::app {
namespace {

constexpr int kLowest = 36;   // C2
constexpr int kHighest = 96;  // C7
constexpr int kWhiteKeys = 36;

}  // namespace

KeyboardView::KeyboardView(juce::MidiKeyboardState& keyboardState)
    : juce::MidiKeyboardComponent(keyboardState, juce::KeyboardComponentBase::horizontalKeyboard) {
  setAvailableRange(kLowest, kHighest);
  setScrollButtonsVisible(false);
  setBlackNoteLengthProportion(0.62f);
  setVelocity(0.8f, false);
  setColour(shadowColourId, juce::Colours::transparentBlack);
  setColour(keySeparatorLineColourId, palette::border);
  setWantsKeyboardFocus(false);
}

void KeyboardView::setDetected(const std::bitset<128>& notes) {
  if (notes != detected_) {
    detected_ = notes;
    repaint();
  }
}

void KeyboardView::resized() {
  if (getWidth() > 0) {
    setKeyWidth(static_cast<float>(getWidth()) / kWhiteKeys);  // fill the width exactly
  }
  juce::MidiKeyboardComponent::resized();
}

void KeyboardView::drawWhiteNote(int midiNoteNumber, juce::Graphics& g, juce::Rectangle<float> area, bool isDown,
                                 bool isOver, juce::Colour /*lineColour*/, juce::Colour /*textColour*/) {
  g.setColour(isDown ? palette::foreground : isOver ? palette::border.withAlpha(0.6f) : palette::background);
  g.fillRect(area);
  g.setColour(palette::border);
  g.drawVerticalLine(juce::roundToInt(area.getRight()) - 1, area.getY(), area.getBottom());

  if (midiNoteNumber % 12 == 0 && !isDown) {
    g.setColour(palette::muted);
    g.setFont(palette::font(11.0f));
    g.drawText(juce::String::fromUTF8(noteLabel(midiNoteNumber).data()), area.withTrimmedBottom(4.0f),
               juce::Justification::centredBottom);
  }
  if (detected_[static_cast<std::size_t>(midiNoteNumber)]) {
    drawDetected(g, area, isDown);
  }
}

void KeyboardView::drawBlackNote(int midiNoteNumber, juce::Graphics& g, juce::Rectangle<float> area, bool isDown,
                                 bool isOver, juce::Colour /*noteFillColour*/) {
  const auto key = area.reduced(1.0f, 0.0f);
  g.setColour(isDown ? palette::foreground : isOver ? palette::muted.withAlpha(0.5f) : palette::border);
  g.fillRoundedRectangle(key.withTrimmedTop(-4.0f), 3.0f);  // round only the bottom corners
  if (detected_[static_cast<std::size_t>(midiNoteNumber)]) {
    drawDetected(g, key, isDown);
  }
}

void KeyboardView::drawDetected(juce::Graphics& g, juce::Rectangle<float> key, bool isDown) const {
  // Dark on a played (white) key, white on an unplayed one.
  g.setColour(isDown ? palette::background : palette::foreground);
  const auto ring = key.reduced(3.0f);
  g.drawRoundedRectangle(ring, 3.0f, 1.5f);
  const float dot = juce::jmin(8.0f, key.getWidth() * 0.4f);
  g.fillEllipse(juce::Rectangle<float>(dot, dot).withCentre({key.getCentreX(), ring.getBottom() - dot * 2.5f}));
}

}  // namespace polysynth::app
