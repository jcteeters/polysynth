#include "ui/spectrum_view.hpp"

#include <cmath>

#include "ui/palette.hpp"

namespace polysynth::app {
namespace {

// Must match the band edges in Analyzer.
constexpr float kLowHz = 30.0f;
constexpr float kHighHz = 8000.0f;

float xOf(float hz, juce::Rectangle<float> area) {
  return area.getX() + area.getWidth() * std::log(hz / kLowHz) / std::log(kHighHz / kLowHz);
}

}  // namespace

void SpectrumView::setBands(const SpectrumBands& bands) {
  bands_ = bands;
  repaint();
}

void SpectrumView::paint(juce::Graphics& g) {
  Card::paint(g);
  auto area = content().toFloat();
  const auto labels = area.removeFromBottom(16.0f);

  g.setFont(palette::font(11.0f));
  for (float hz = 55.0f; hz < kHighHz; hz *= 2.0f) {
    const float x = xOf(hz, area);
    g.setColour(palette::border);
    g.drawVerticalLine(juce::roundToInt(x), area.getY(), area.getBottom());
    g.setColour(palette::muted);
    const auto text = hz >= 1000.0f ? juce::String(hz / 1000.0f, 1) + "k" : juce::String(juce::roundToInt(hz));
    g.drawText(text, juce::Rectangle<float>(40.0f, labels.getHeight()).withCentre({x, labels.getCentreY()}),
               juce::Justification::centred);
  }

  juce::Path curve;
  curve.startNewSubPath(area.getBottomLeft());
  for (int i = 0; i < kSpectrumBands; ++i) {
    const float x = area.getX() + area.getWidth() * (static_cast<float>(i) + 0.5f) / kSpectrumBands;
    const float level = juce::jlimit(0.0f, 1.0f, bands_[static_cast<std::size_t>(i)]);
    curve.lineTo(x, area.getBottom() - level * area.getHeight());
  }
  curve.lineTo(area.getBottomRight());
  curve.closeSubPath();

  g.setColour(palette::foreground.withAlpha(0.15f));
  g.fillPath(curve);
  g.setColour(palette::foreground);
  g.strokePath(curve, juce::PathStrokeType(1.0f));
}

}  // namespace polysynth::app
