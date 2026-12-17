#include "ui/knob.hpp"

#include <cmath>

#include "processor/parameters.hpp"
#include "ui/palette.hpp"

namespace polysynth::app {
namespace {

constexpr int kCaptionHeight = 14;
constexpr int kDragPixels = 160;  // vertical drag for the whole range

juce::String signedText(const juce::String& text, double value) { return value > 0.0 ? "+" + text : text; }

}  // namespace

juce::String formatValue(ParamId id, double value) {
  const auto& s = spec(id);
  if (s.unit == "oct") {
    return s.integer ? signedText(juce::String(juce::roundToInt(value)), value)
                     : signedText(juce::String(value, 1) + " oct", value);
  }
  if (s.unit == "cents") {
    const int cents = juce::roundToInt(value);
    return signedText(juce::String(cents) + " ct", cents);
  }
  if (s.integer) {
    return juce::String(juce::roundToInt(value));
  }
  if (s.unit == "s") {
    return value < 1.0 ? juce::String(juce::roundToInt(value * 1000.0)) + " ms" : juce::String(value, 2) + " s";
  }
  if (s.unit == "Hz") {
    return value < 1000.0 ? juce::String(juce::roundToInt(value)) + " Hz" : juce::String(value / 1000.0, 1) + " kHz";
  }
  if (s.unit == "dB") {
    return juce::String(value, 1) + " dB";
  }
  return juce::String(value, 2);
}

juce::String shortName(ParamId id) {
  const auto name = spec(id).name;
  juce::String text(name.data(), name.size());
  for (const char* prefix : {"Filter ", "Amp "}) {
    if (text.startsWith(prefix)) {
      return text.substring(juce::String(prefix).length());
    }
  }
  if (text.startsWith("Osc ")) {
    return text.fromFirstOccurrenceOf(" ", false, false).fromFirstOccurrenceOf(" ", false, false);
  }
  return text;
}

Knob::Knob(juce::AudioProcessorValueTreeState& parameters, ParamId id, Caption caption) : id_(id), caption_(caption) {
  slider_.setSliderStyle(juce::Slider::RotaryVerticalDrag);
  slider_.setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0);
  // 270 degrees, from 7:30 to 4:30, clockwise from 12 o'clock.
  slider_.setRotaryParameters(juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
  slider_.setMouseDragSensitivity(kDragPixels);
  slider_.setTitle(juce::String(spec(id).name.data(), spec(id).name.size()));
  slider_.addListener(this);
  slider_.addMouseListener(this, false);
  if (caption_ == Caption::None) {
    slider_.setPopupDisplayEnabled(true, true, nullptr);
  }
  addAndMakeVisible(slider_);

  // The attachment sets the range (and the log skew) and replaces the text
  // functions, so the formatter and the reset value go on afterwards.
  attachment_ = std::make_unique<juce::SliderParameterAttachment>(*parameters.getParameter(paramId(id)), slider_);
  slider_.textFromValueFunction = [id](double value) { return formatValue(id, value); };
  slider_.setDoubleClickReturnValue(true, static_cast<double>(spec(id).defaultValue));
}

Knob::~Knob() { slider_.removeListener(this); }

void Knob::resized() {
  auto area = getLocalBounds();
  if (caption_ == Caption::Label) {
    area.removeFromTop(kCaptionHeight + 4);
  }
  const int size = juce::jmin(area.getWidth(), area.getHeight());
  slider_.setBounds(area.withSizeKeepingCentre(size, size));
}

void Knob::paint(juce::Graphics& g) {
  if (caption_ != Caption::Label) {
    return;
  }
  const bool showValue = slider_.isMouseOverOrDragging() || slider_.hasKeyboardFocus(false);
  g.setColour(showValue ? palette::foreground : palette::muted);
  g.setFont(showValue ? palette::monoFont(11.0f) : palette::font(11.0f));
  g.drawText(showValue ? formatValue(id_, slider_.getValue()) : shortName(id_),
             getLocalBounds().removeFromTop(kCaptionHeight), juce::Justification::centred);
}

void Knob::mouseEnter(const juce::MouseEvent&) { repaint(); }
void Knob::mouseExit(const juce::MouseEvent&) { repaint(); }
void Knob::sliderValueChanged(juce::Slider*) { repaint(); }
void Knob::sliderDragStarted(juce::Slider*) { repaint(); }
void Knob::sliderDragEnded(juce::Slider*) { repaint(); }

}  // namespace polysynth::app
