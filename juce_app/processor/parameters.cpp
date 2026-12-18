#include "processor/parameters.hpp"

#include <cmath>
#include <memory>

namespace polysynth::app {
namespace {

juce::String toString(std::string_view text) { return juce::String(text.data(), text.size()); }

std::unique_ptr<juce::RangedAudioParameter> makeParameter(const ParamSpec& spec) {
  const juce::ParameterID id{toString(spec.id), 1};
  const auto name = toString(spec.name);

  if (spec.id.ends_with("_wave")) {
    juce::StringArray choices;
    for (std::string_view choice : spec.id == "lfo_wave" ? kLfoWaveNames : kOscWaveNames) choices.add(toString(choice));
    return std::make_unique<juce::AudioParameterChoice>(id, name, choices, static_cast<int>(spec.defaultValue));
  }
  if (spec.id.ends_with("_on") || spec.id.ends_with("_sync")) {
    return std::make_unique<juce::AudioParameterBool>(id, name, spec.defaultValue > 0.5f);
  }
  if (spec.integer) {
    return std::make_unique<juce::AudioParameterInt>(id, name, static_cast<int>(spec.min), static_cast<int>(spec.max),
                                                     static_cast<int>(spec.defaultValue));
  }

  juce::NormalisableRange<float> range{spec.min, spec.max};
  if (spec.logScale) {
    // Puts the geometric mean at the centre of a slider or host automation
    // lane, so each half covers the same ratio (e.g. 20 Hz-632 Hz-20 kHz).
    range.setSkewForCentre(std::sqrt(spec.min * spec.max));
  }
  return std::make_unique<juce::AudioParameterFloat>(id, name, range, spec.defaultValue,
                                                     juce::AudioParameterFloatAttributes().withLabel(toString(spec.unit)));
}

}  // namespace

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout() {
  juce::AudioProcessorValueTreeState::ParameterLayout layout;
  for (const auto& spec : kParamSpecs) {
    layout.add(makeParameter(spec));
  }
  layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{kInputParamId, 1}, "Analyse",
                                                          juce::StringArray{"Synth", "Input"}, 0));
  return layout;
}

juce::String paramId(ParamId id) { return toString(spec(id).id); }

}  // namespace polysynth::app
