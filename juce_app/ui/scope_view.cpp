#include "ui/scope_view.hpp"

#include "ui/palette.hpp"

namespace polysynth::app {
namespace {

constexpr int kDivisionsX = 10;
constexpr int kDivisionsY = 8;
constexpr int kFooterHeight = 18;

}  // namespace

ScopeView::ScopeView() : Card("Oscilloscope") {
  timePerDivision_.setSliderStyle(juce::Slider::LinearHorizontal);
  timePerDivision_.setTextBoxStyle(juce::Slider::TextBoxRight, false, 64, 20);
  timePerDivision_.setRange(0.5, 10.0);
  timePerDivision_.setSkewFactorFromMidPoint(2.0);
  timePerDivision_.setValue(ScopeSettings{}.windowSeconds * 1000.0 / kDivisionsX, juce::dontSendNotification);
  timePerDivision_.setNumDecimalPlacesToDisplay(1);
  timePerDivision_.setTextValueSuffix(" ms/div");
  timePerDivision_.onValueChange = [this] { settingsChanged(); };
  addAndMakeVisible(timePerDivision_);

  for (auto* button : {&lock_, &freeze_}) {
    button->setClickingTogglesState(true);
    addAndMakeVisible(button);
  }
  lock_.setToggleState(ScopeSettings{}.lockToPitch, juce::dontSendNotification);
  lock_.setTooltip("Snap the window to whole periods of the lowest note");
  lock_.onClick = [this] { settingsChanged(); };
  freeze_.setTooltip("Hold the current trace");
  freeze_.onClick = [this] { repaint(); };
}

void ScopeView::setFrame(const ScopeFrame& frame) {
  if (freeze_.getToggleState()) {
    return;
  }
  frame_ = frame;
  repaint();
}

void ScopeView::settingsChanged() {
  if (onSettingsChanged) {
    ScopeSettings settings;
    settings.windowSeconds = static_cast<float>(timePerDivision_.getValue() * kDivisionsX / 1000.0);
    settings.lockToPitch = lock_.getToggleState();
    onSettingsChanged(settings);
  }
}

juce::Rectangle<float> ScopeView::screen() const {
  return content().withTrimmedBottom(kFooterHeight + 4).toFloat();
}

void ScopeView::resized() {
  auto header = headerSpace();
  freeze_.setBounds(header.removeFromRight(64).reduced(0, 1));
  header.removeFromRight(6);
  lock_.setBounds(header.removeFromRight(56).reduced(0, 1));
  header.removeFromRight(palette::gap);
  timePerDivision_.setBounds(header.removeFromRight(juce::jmin(220, header.getWidth())));
}

void ScopeView::paint(juce::Graphics& g) {
  Card::paint(g);
  const auto area = screen();

  // Grid, then a brighter centre line.
  g.setColour(palette::border);
  for (int i = 1; i < kDivisionsX; ++i) {
    const float x = area.getX() + area.getWidth() * static_cast<float>(i) / kDivisionsX;
    g.drawVerticalLine(juce::roundToInt(x), area.getY(), area.getBottom());
  }
  for (int i = 1; i < kDivisionsY; ++i) {
    const float y = area.getY() + area.getHeight() * static_cast<float>(i) / kDivisionsY;
    g.drawHorizontalLine(juce::roundToInt(y), area.getX(), area.getRight());
  }
  g.drawRect(area);
  g.setColour(palette::muted.withAlpha(0.5f));
  g.drawHorizontalLine(juce::roundToInt(area.getCentreY()), area.getX(), area.getRight());

  // The trace: kScopePoints samples spread across the width.
  juce::Path trace;
  const float halfHeight = area.getHeight() * 0.5f;
  for (int i = 0; i < kScopePoints; ++i) {
    const float x = area.getX() + area.getWidth() * static_cast<float>(i) / (kScopePoints - 1);
    const float y = area.getCentreY() - juce::jlimit(-1.0f, 1.0f, frame_.samples[static_cast<std::size_t>(i)]) * halfHeight;
    if (i == 0) {
      trace.startNewSubPath(x, y);
    } else {
      trace.lineTo(x, y);
    }
  }
  g.setColour(palette::foreground);
  g.strokePath(trace, juce::PathStrokeType(1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

  // Footer: the time actually shown and the auto-gain.
  auto footer = content().removeFromBottom(kFooterHeight);
  g.setColour(palette::muted);
  g.setFont(palette::monoFont(12.0f));
  juce::String left = juce::String(frame_.windowSeconds * 1000.0f / kDivisionsX, 2) + " ms/div";
  if (frame_.periods > 0.0f) {
    left << "   " << juce::String(juce::roundToInt(frame_.periods)) << " periods";
  }
  if (freeze_.getToggleState()) {
    left << "   frozen";
  }
  g.drawText(left, footer, juce::Justification::centredLeft);
  g.drawText(juce::String::fromUTF8("\xc3\x97") + juce::String(frame_.gain, 1), footer, juce::Justification::centredRight);
}

}  // namespace polysynth::app
