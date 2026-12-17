#include "ui/controls.hpp"

#include "processor/parameters.hpp"
#include "ui/palette.hpp"

namespace polysynth::app {
namespace {

// Left column, then right column.
constexpr std::array<ParamId, 8> kLayout{
    ParamId::AmpAttack, ParamId::AmpDecay,  ParamId::AmpSustain, ParamId::AmpRelease,
    ParamId::Cutoff,    ParamId::Resonance, ParamId::Gain,       ParamId::Voices,
};

constexpr int kRowHeight = 28;
constexpr int kLabelWidth = 72;

juce::RangedAudioParameter& parameterFor(juce::AudioProcessorValueTreeState& parameters, ParamId id) {
  return *parameters.getParameter(paramId(id));
}

}  // namespace

juce::String formatValue(ParamId id, double value) {
  const auto unit = spec(id).unit;
  if (spec(id).integer) {
    return juce::String(juce::roundToInt(value));
  }
  if (unit == "s") {
    return value < 1.0 ? juce::String(juce::roundToInt(value * 1000.0)) + " ms" : juce::String(value, 2) + " s";
  }
  if (unit == "Hz") {
    return value < 1000.0 ? juce::String(juce::roundToInt(value)) + " Hz" : juce::String(value / 1000.0, 1) + " kHz";
  }
  if (unit == "dB") {
    return juce::String(value, 1) + " dB";
  }
  return juce::String(value, 2);
}

Controls::Controls(juce::AudioProcessorValueTreeState& parameters)
    : Card("Synth"),
      waveform_(parameterFor(parameters, oscParam(0, OscField::Wave)), {"Sine", "Saw", "Square", "Triangle"}) {
  addAndMakeVisible(waveform_);

  for (std::size_t i = 0; i < rows_.size(); ++i) {
    auto& row = rows_[i];
    row.id = kLayout[i];
    const auto name = spec(row.id).name;

    row.label.setText(juce::String(name.data(), name.size()), juce::dontSendNotification);
    row.label.setFont(palette::font(13.0f));
    row.label.setColour(juce::Label::textColourId, palette::muted);
    addAndMakeVisible(row.label);

    row.slider.setSliderStyle(juce::Slider::LinearHorizontal);
    row.slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 64, kRowHeight - 8);
    addAndMakeVisible(row.slider);

    // The attachment sets the range (including the log skew) and replaces
    // the text functions, so the formatter goes on afterwards.
    row.attachment = std::make_unique<juce::SliderParameterAttachment>(parameterFor(parameters, row.id), row.slider);
    row.slider.textFromValueFunction = [id = row.id](double value) { return formatValue(id, value); };
    row.slider.updateText();
  }
}

void Controls::resized() {
  auto area = content();
  waveform_.setBounds(area.removeFromTop(kRowHeight));
  area.removeFromTop(palette::gap);

  const int columnWidth = (area.getWidth() - palette::gap * 2) / 2;
  const auto left = area.removeFromLeft(columnWidth);
  area.removeFromLeft(palette::gap * 2);
  const auto right = area;

  const std::size_t perColumn = rows_.size() / 2;
  for (std::size_t i = 0; i < rows_.size(); ++i) {
    auto column = i < perColumn ? left : right;
    auto bounds = column.withTrimmedTop(static_cast<int>(i % perColumn) * kRowHeight).withHeight(kRowHeight);
    rows_[i].label.setBounds(bounds.removeFromLeft(kLabelWidth));
    rows_[i].slider.setBounds(bounds);
  }
}

}  // namespace polysynth::app
