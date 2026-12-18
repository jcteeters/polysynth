#include "ui/wave_picker.hpp"

#include <cmath>

#include "ui/palette.hpp"

namespace polysynth::app {
namespace {

// The glyphs are drawn in a 16 x 10 box (as on the web page), then scaled.
constexpr float kGlyphWidth = 16.0f;
constexpr float kGlyphHeight = 10.0f;

juce::Path glyphIn16By10(std::string_view name) {
  juce::Path p;
  const auto line = [&p](std::initializer_list<juce::Point<float>> points) {
    bool first = true;
    for (auto point : points) {
      if (first) {
        p.startNewSubPath(point);
      } else {
        p.lineTo(point);
      }
      first = false;
    }
  };
  if (name == "Sine") {
    p.startNewSubPath(0.0f, 5.0f);
    for (int i = 1; i <= 16; ++i) {
      const float t = static_cast<float>(i) / 16.0f;
      p.lineTo(t * kGlyphWidth, 5.0f - 4.0f * std::sin(t * juce::MathConstants<float>::twoPi));
    }
  } else if (name == "Saw") {
    line({{0, 9}, {8, 1}, {8, 9}, {16, 1}});
  } else if (name == "Square") {
    line({{0, 9}, {0, 1}, {8, 1}, {8, 9}, {16, 9}, {16, 1}});
  } else if (name == "Triangle") {
    line({{0, 9}, {8, 1}, {16, 9}});  // one peak: a cycle from the centre reads as a pointy sine
  } else if (name == "Noise") {
    constexpr std::array<float, 14> heights{5, 2, 7, 3, 8, 1.5f, 6, 4, 8.5f, 2.5f, 6.5f, 3.5f, 7.5f, 5};
    p.startNewSubPath(0.0f, heights[0]);
    for (std::size_t i = 1; i < heights.size(); ++i)
      p.lineTo(static_cast<float>(i) / static_cast<float>(heights.size() - 1) * kGlyphWidth, heights[i]);
  } else if (name == "Random") {
    constexpr std::array<float, 4> levels{3, 7, 2, 6};
    for (std::size_t i = 0; i < levels.size(); ++i)
      line({{static_cast<float>(i) * 4.0f, levels[i]}, {static_cast<float>(i + 1) * 4.0f, levels[i]}});
  }
  return p;
}

}  // namespace

juce::Path waveGlyph(std::string_view name, juce::Rectangle<float> box) {
  auto path = glyphIn16By10(name);
  path.applyTransform(juce::AffineTransform::scale(box.getWidth() / kGlyphWidth, box.getHeight() / kGlyphHeight)
                          .translated(box.getX(), box.getY()));
  return path;
}

WavePicker::WavePicker(juce::RangedAudioParameter& parameter, const std::array<std::string_view, 5>& names)
    : names_(names) {
  setWantsKeyboardFocus(true);
  setTitle(parameter.getName(64));
  // The attachment reports the choice index on the message thread whenever
  // it changes, from the UI or the host.
  attachment_ = std::make_unique<juce::ParameterAttachment>(parameter, [this](float value) {
    selected_ = juce::roundToInt(value);
    repaint();
  });
  attachment_->sendInitialUpdate();
}

juce::Rectangle<float> WavePicker::cell(int index) const {
  auto inner = getLocalBounds().toFloat().reduced(2.0f);
  return inner.withWidth(static_cast<float>(kCellWidth)).translated(static_cast<float>(index * kCellWidth), 0.0f);
}

void WavePicker::paint(juce::Graphics& g) {
  const auto bounds = getLocalBounds().toFloat().reduced(0.5f);
  g.setColour(hasKeyboardFocus(false) ? palette::foreground : palette::border);
  g.drawRoundedRectangle(bounds, palette::controlRadius, 1.0f);

  for (int i = 0; i < static_cast<int>(names_.size()); ++i) {
    const auto box = cell(i);
    const bool on = i == selected_;
    if (on) {
      g.setColour(palette::foreground);
      g.fillRoundedRectangle(box, palette::controlRadius - 2.0f);
    }
    g.setColour(on ? palette::background : palette::muted);
    const auto glyph = box.withSizeKeepingCentre(20.0f, 12.0f);
    g.strokePath(waveGlyph(names_[static_cast<std::size_t>(i)], glyph),
                 juce::PathStrokeType(1.5f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
  }
}

void WavePicker::choose(int index) {
  index = juce::jlimit(0, static_cast<int>(names_.size()) - 1, index);
  if (index != selected_) {
    attachment_->setValueAsCompleteGesture(static_cast<float>(index));
  }
}

void WavePicker::mouseDown(const juce::MouseEvent& event) {
  for (int i = 0; i < static_cast<int>(names_.size()); ++i) {
    if (cell(i).contains(event.position)) {
      choose(i);
    }
  }
}

bool WavePicker::keyPressed(const juce::KeyPress& key) {
  if (key.isKeyCode(juce::KeyPress::leftKey)) {
    choose(selected_ - 1);
    return true;
  }
  if (key.isKeyCode(juce::KeyPress::rightKey)) {
    choose(selected_ + 1);
    return true;
  }
  return false;
}

}  // namespace polysynth::app
