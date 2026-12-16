#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "params.hpp"

namespace polysynth::app {

/// Parameter ID of the analysis source: 0 = the synth's output, 1 = the
/// audio input (a microphone or an instrument). Not part of the core,
/// which analyses whatever it is given.
inline constexpr const char* kInputParamId = "input";

/// The host-visible parameters: one per entry of the core's kParamSpecs
/// (same IDs, ranges and defaults as the web sliders), plus the input.
juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

/// The parameter ID of a core parameter, e.g. "cutoff".
juce::String paramId(ParamId id);

}  // namespace polysynth::app
