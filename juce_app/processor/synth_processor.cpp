#include "processor/synth_processor.hpp"

#include <algorithm>

#include "processor/parameters.hpp"
#include "ui/editor.hpp"

namespace polysynth::app {

// The audio input is only needed to analyse a microphone or instrument.
// The standalone app enables it so the device settings offer one; in a
// host it starts disabled, so the plugin loads as a plain instrument.
juce::AudioProcessor::BusesProperties SynthProcessor::buses() {
  const bool standalone = juce::PluginHostType::getPluginLoadedAs() == wrapperType_Standalone;
  return BusesProperties()
      .withInput("Input", juce::AudioChannelSet::stereo(), standalone)
      .withOutput("Output", juce::AudioChannelSet::stereo(), true);
}

SynthProcessor::SynthProcessor()
    : AudioProcessor(buses()), parameters_(*this, nullptr, "PolySynth", createParameterLayout()) {
  for (std::size_t i = 0; i < kParamCount; ++i) {
    paramValues_[i] = parameters_.getRawParameterValue(paramId(static_cast<ParamId>(i)));
  }
  analyseInput_ = parameters_.getRawParameterValue(kInputParamId);
}

SynthProcessor::~SynthProcessor() { analysis_.stop(); }

void SynthProcessor::prepareToPlay(double sampleRate, int /*maximumBlockSize*/) {
  engine_.prepare(sampleRate);
  syncParameters();
  keyboardState_.reset();
  analysis_.start(sampleRate);
}

void SynthProcessor::releaseResources() { analysis_.stop(); }

bool SynthProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
  const auto output = layouts.getMainOutputChannelSet();
  const auto input = layouts.getMainInputChannelSet();
  const bool outputOk = output == juce::AudioChannelSet::mono() || output == juce::AudioChannelSet::stereo();
  const bool inputOk = input.isDisabled() || input == juce::AudioChannelSet::mono() ||
                       input == juce::AudioChannelSet::stereo();
  return outputOk && inputOk;
}

double SynthProcessor::getTailLengthSeconds() const { return spec(ParamId::AmpRelease).max; }

void SynthProcessor::syncParameters() {
  for (std::size_t i = 0; i < kParamCount; ++i) {
    const auto id = static_cast<ParamId>(i);
    const float value = paramValues_[i]->load(std::memory_order_relaxed);
    if (!juce::exactlyEqual(value, engine_.param(id))) {  // skip values that haven't changed
      engine_.setParam(id, value);
    }
  }
}

void SynthProcessor::handleMidi(const juce::MidiMessage& message) {
  if (message.isNoteOn()) {
    engine_.noteOn(message.getNoteNumber(), message.getFloatVelocity());
  } else if (message.isNoteOff()) {
    engine_.noteOff(message.getNoteNumber());
  } else if (message.isAllNotesOff() || message.isAllSoundOff()) {
    engine_.allNotesOff();
  }
}

void SynthProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
  const juce::ScopedNoDenormals noDenormals;
  const int n = buffer.getNumSamples();
  const int outputs = getTotalNumOutputChannels();
  const bool analyseInput = analyseInput_->load(std::memory_order_relaxed) > 0.5f;

  // The input shares the buffer with the output, so copy it out first.
  if (analyseInput && getTotalNumInputChannels() > 0) {
    analysis_.push(buffer.getReadPointer(0), n);
  }

  keyboardState_.processNextMidiBuffer(midi, 0, n, true);  // adds on-screen key presses
  syncParameters();

  if (outputs == 0) {
    return;
  }
  // Render between MIDI events so notes start on the right sample.
  float* out = buffer.getWritePointer(0);
  int done = 0;
  for (const auto event : midi) {
    const int at = std::clamp(event.samplePosition, done, n);
    engine_.process(out + done, at - done);
    done = at;
    handleMidi(event.getMessage());
  }
  engine_.process(out + done, n - done);

  for (int channel = 1; channel < outputs; ++channel) {
    buffer.copyFrom(channel, 0, buffer, 0, 0, n);
  }
  for (int channel = outputs; channel < buffer.getNumChannels(); ++channel) {
    buffer.clear(channel, 0, n);
  }

  if (!analyseInput) {
    analysis_.push(out, n);
  }
}

juce::AudioProcessorEditor* SynthProcessor::createEditor() { return new Editor(*this); }

void SynthProcessor::getStateInformation(juce::MemoryBlock& destData) {
  if (const auto xml = parameters_.copyState().createXml()) {
    copyXmlToBinary(*xml, destData);
  }
}

void SynthProcessor::setStateInformation(const void* data, int sizeInBytes) {
  if (const auto xml = getXmlFromBinary(data, sizeInBytes); xml && xml->hasTagName(parameters_.state.getType())) {
    parameters_.replaceState(juce::ValueTree::fromXml(*xml));
  }
}

}  // namespace polysynth::app

// JUCE's plugin wrappers call this to create the processor.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new polysynth::app::SynthProcessor(); }
