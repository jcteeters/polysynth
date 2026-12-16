#pragma once

#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace polysynth::app {

/// A row of buttons, one per choice of a choice parameter, with the
/// selected one filled white (the site's Segmented control).
class Segmented final : public juce::Component {
 public:
  Segmented(juce::RangedAudioParameter& parameter, const juce::StringArray& labels);

  void resized() override;

 private:
  void select(int index);

  juce::OwnedArray<juce::TextButton> buttons_;
  std::unique_ptr<juce::ParameterAttachment> attachment_;
};

}  // namespace polysynth::app
