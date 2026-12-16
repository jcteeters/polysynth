#include "ui/card.hpp"

#include "ui/palette.hpp"

namespace polysynth::app {
namespace {

constexpr int kTitleHeight = 24;

}  // namespace

void Card::paint(juce::Graphics& g) {
  const auto bounds = getLocalBounds().toFloat().reduced(0.5f);
  g.setColour(palette::border);
  g.drawRoundedRectangle(bounds, palette::cornerRadius, 1.0f);

  g.setColour(palette::muted);
  g.setFont(palette::font(13.0f));
  g.drawText(title_, getLocalBounds().reduced(palette::padding, 0).withTrimmedTop(palette::padding - 4).withHeight(kTitleHeight),
             juce::Justification::centredLeft);
}

juce::Rectangle<int> Card::content() const {
  return getLocalBounds().reduced(palette::padding).withTrimmedTop(kTitleHeight);
}

juce::Rectangle<int> Card::headerSpace() const {
  const int titleWidth = juce::GlyphArrangement::getStringWidthInt(palette::font(13.0f), title_) + palette::gap;
  return getLocalBounds()
      .reduced(palette::padding, 0)
      .withTrimmedTop(palette::padding - 4)
      .withHeight(kTitleHeight)
      .withTrimmedLeft(titleWidth);
}

}  // namespace polysynth::app
