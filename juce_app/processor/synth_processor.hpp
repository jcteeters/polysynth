#pragma once

#include <array>
#include <atomic>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include "engine.hpp"
#include "processor/analysis_thread.hpp"

namespace polysynth::app {

/// The plugin: MIDI in, the core's synth out, and a copy of the audio
/// (the synth's own output, or the audio input) sent to the analysis thread.
///
/// The audio thread only renders, reads parameters from atomics and pushes
/// samples into a lock-free FIFO; detection runs on AnalysisThread.
class SynthProcessor final : public juce::AudioProcessor {
 public:
  SynthProcessor();
  ~SynthProcessor() override;

  void prepareToPlay(double sampleRate, int maximumBlockSize) override;
  void releaseResources() override;
  bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
  void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;
  using AudioProcessor::processBlock;

  juce::AudioProcessorEditor* createEditor() override;
  bool hasEditor() const override { return true; }

  const juce::String getName() const override { return JucePlugin_Name; }
  bool acceptsMidi() const override { return true; }
  bool producesMidi() const override { return false; }
  double getTailLengthSeconds() const override;

  int getNumPrograms() override { return 1; }
  int getCurrentProgram() override { return 0; }
  void setCurrentProgram(int) override {}
  const juce::String getProgramName(int) override { return {}; }
  void changeProgramName(int, const juce::String&) override {}

  void getStateInformation(juce::MemoryBlock& destData) override;
  void setStateInformation(const void* data, int sizeInBytes) override;

  juce::AudioProcessorValueTreeState& parameters() { return parameters_; }
  /// Keys held, from MIDI and the on-screen keyboard.
  juce::MidiKeyboardState& keyboardState() { return keyboardState_; }
  AnalysisThread& analysis() { return analysis_; }

 private:
  static BusesProperties buses();
  void syncParameters();
  void handleMidi(const juce::MidiMessage& message);

  juce::AudioProcessorValueTreeState parameters_;
  std::array<std::atomic<float>*, kParamCount> paramValues_{};
  std::atomic<float>* analyseInput_ = nullptr;
  juce::MidiKeyboardState keyboardState_;
  Engine engine_;
  AnalysisThread analysis_;
};

}  // namespace polysynth::app
