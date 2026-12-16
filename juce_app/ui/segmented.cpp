#include "ui/segmented.hpp"

namespace polysynth::app {

Segmented::Segmented(juce::RangedAudioParameter& parameter, const juce::StringArray& labels) {
  for (int i = 0; i < labels.size(); ++i) {
    auto* button = buttons_.add(new juce::TextButton(labels[i]));
    button->setClickingTogglesState(false);
    button->onClick = [this, i] { attachment_->setValueAsCompleteGesture(static_cast<float>(i)); };
    addAndMakeVisible(button);
  }
  // The attachment reports the parameter's value (the choice index) on the
  // message thread whenever it changes, from the UI or the host.
  attachment_ = std::make_unique<juce::ParameterAttachment>(
      parameter, [this](float value) { select(juce::roundToInt(value)); });
  attachment_->sendInitialUpdate();
}

void Segmented::select(int index) {
  for (int i = 0; i < buttons_.size(); ++i) {
    buttons_[i]->setToggleState(i == index, juce::dontSendNotification);
  }
}

void Segmented::resized() {
  auto area = getLocalBounds();
  const int count = buttons_.size();
  const int gap = 4;
  const int width = (area.getWidth() - gap * (count - 1)) / juce::jmax(1, count);
  for (auto* button : buttons_) {
    button->setBounds(area.removeFromLeft(width));
    area.removeFromLeft(gap);
  }
}

}  // namespace polysynth::app
