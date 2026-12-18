#include "ui/patch_panel.hpp"

#include "processor/parameters.hpp"
#include "synth/oscillator.hpp"
#include "ui/palette.hpp"

namespace polysynth::app {
namespace {

constexpr int kSectionTitleHeight = 24;
constexpr int kOscDial = 40;   // the same size as every other knob
constexpr int kRowHeight = 58;  // a caption and the dial
constexpr int kRowGap = 2;
constexpr int kNumberWidth = 14;
constexpr int kRemoveWidth = 22;
constexpr int kKnobGap = 8;
constexpr int kSlotKnobGap = 4;
constexpr int kKnobWidth = 56;     // a 40 px dial and its caption
constexpr int kKnobHeight = 58;

constexpr std::array<OscField, 4> kSlotKnobs{OscField::Octave, OscField::Detune, OscField::Shape, OscField::Level};

/// The width of `count` knobs side by side.
constexpr int knobsWidth(int count) { return count * kKnobWidth + (count - 1) * kKnobGap; }

/// An oscillator row: number, waves, four small knobs, remove.
constexpr int kSlotWidth = kNumberWidth + 6 + WavePicker::kCellWidth * 5 + 4 + 6 + 4 * (kOscDial + 16) +
                           3 * kSlotKnobGap + 6 + kRemoveWidth;

}  // namespace

void AddSlotButton::paintButton(juce::Graphics& g, bool highlighted, bool down) {
  const auto bounds = getLocalBounds().toFloat().reduced(0.5f);
  juce::Path outline;
  outline.addRoundedRectangle(bounds, palette::controlRadius);
  juce::Path dashed;
  const float dashes[] = {4.0f, 3.0f};
  juce::PathStrokeType(1.0f).createDashedStroke(dashed, outline, dashes, 2);
  g.setColour(highlighted || down || hasKeyboardFocus(false) ? palette::muted : palette::border);
  g.fillPath(dashed);
  g.setColour(highlighted || down ? palette::foreground : palette::muted);
  g.setFont(palette::font(12.0f));
  g.drawText(getButtonText(), getLocalBounds(), juce::Justification::centred);
}

PatchPanel::PatchPanel(juce::AudioProcessorValueTreeState& parameters)
    : Card("Synth"),
      parameters_(parameters),
      lfoWave_(*parameters.getParameter(paramId(ParamId::LfoWave)), kLfoWaveNames) {
  for (int s = 0; s < kOscillators; ++s) {
    auto& slot = slots_[static_cast<std::size_t>(s)];
    slot.wave = std::make_unique<WavePicker>(*parameters_.getParameter(paramId(oscParam(s, OscField::Wave))),
                                             kOscWaveNames);
    addChildComponent(*slot.wave);

    for (std::size_t k = 0; k < kSlotKnobs.size(); ++k) {
      slot.knobs[k] = std::make_unique<Knob>(parameters_, oscParam(s, kSlotKnobs[k]), kOscDial);
      addChildComponent(*slot.knobs[k]);
    }

    slot.remove.setTooltip("Remove oscillator " + juce::String(s + 1));
    slot.remove.onClick = [this, s] { set(oscParam(s, OscField::On), 0.0f); };
    addChildComponent(slot.remove);

    parameters_.addParameterListener(paramId(oscParam(s, OscField::On)), this);
    parameters_.addParameterListener(paramId(oscParam(s, OscField::Wave)), this);
  }

  add_.onClick = [this] { addOscillator(); };
  addAndMakeVisible(add_);

  const auto knobs = [this](std::vector<std::unique_ptr<Knob>>& into, std::initializer_list<ParamId> ids) {
    for (ParamId id : ids) {
      into.push_back(std::make_unique<Knob>(parameters_, id));
      addAndMakeVisible(*into.back());
    }
  };
  const auto section = [&](std::size_t index, const char* title, std::initializer_list<ParamId> ids) {
    sections_[index].title = title;
    knobs(sections_[index].knobs, ids);
  };
  section(0, "Filter", {ParamId::Cutoff, ParamId::Resonance, ParamId::EnvAmount});
  section(1, "Filter envelope",
          {ParamId::FilterAttack, ParamId::FilterDecay, ParamId::FilterSustain, ParamId::FilterRelease});
  section(2, "Amp envelope", {ParamId::AmpAttack, ParamId::AmpDecay, ParamId::AmpSustain, ParamId::AmpRelease});
  section(3, "Master", {ParamId::Drive, ParamId::Gain, ParamId::Voices});

  addAndMakeVisible(lfoWave_);
  knobs(lfoTiming_, {ParamId::LfoRate, ParamId::LfoDelay});
  knobs(lfoDepths_, {ParamId::LfoPitch, ParamId::LfoFilter, ParamId::LfoAmp, ParamId::LfoShape});
  keySync_.setClickingTogglesState(true);
  keySync_.setTooltip("Restart the LFO when you play after letting go of every key");
  keySyncAttachment_ =
      std::make_unique<juce::ButtonParameterAttachment>(*parameters_.getParameter(paramId(ParamId::LfoSync)), keySync_);
  addAndMakeVisible(keySync_);

  updateSlots();
}

PatchPanel::~PatchPanel() {
  for (int s = 0; s < kOscillators; ++s) {
    parameters_.removeParameterListener(paramId(oscParam(s, OscField::On)), this);
    parameters_.removeParameterListener(paramId(oscParam(s, OscField::Wave)), this);
  }
  cancelPendingUpdate();
}

float PatchPanel::value(ParamId id) const { return parameters_.getRawParameterValue(paramId(id))->load(); }

void PatchPanel::set(ParamId id, float newValue) {
  auto* parameter = parameters_.getParameter(paramId(id));
  parameter->beginChangeGesture();
  parameter->setValueNotifyingHost(parameter->convertTo0to1(newValue));
  parameter->endChangeGesture();
}

void PatchPanel::addOscillator() {
  for (int s = 0; s < kOscillators; ++s) {
    if (value(oscParam(s, OscField::On)) > 0.5f) {
      continue;
    }
    // A fresh slot, like the default patch: a plain saw at full level.
    set(oscParam(s, OscField::Wave), spec(oscParam(s, OscField::Wave)).defaultValue);
    for (OscField field : kSlotKnobs) {
      set(oscParam(s, field), spec(oscParam(s, field)).defaultValue);
    }
    set(oscParam(s, OscField::On), 1.0f);
    return;
  }
}

void PatchPanel::parameterChanged(const juce::String&, float) { triggerAsyncUpdate(); }

void PatchPanel::handleAsyncUpdate() { updateSlots(); }

void PatchPanel::updateSlots() {
  int rows = 0;
  for (int s = 0; s < kOscillators; ++s) {
    auto& slot = slots_[static_cast<std::size_t>(s)];
    const bool on = value(oscParam(s, OscField::On)) > 0.5f;
    slot.row = on ? rows++ : -1;
    slot.wave->setVisible(on);
    slot.remove.setVisible(on);
    for (auto& knob : slot.knobs) {
      knob->setVisible(on);
    }
    // Noise has no pitch, so its octave and detune do nothing.
    const bool noise = static_cast<Waveform>(juce::roundToInt(value(oscParam(s, OscField::Wave)))) == Waveform::Noise;
    slot.knobs[0]->setEnabled(!noise);
    slot.knobs[1]->setEnabled(!noise);
  }
  for (auto& slot : slots_) {
    slot.remove.setEnabled(rows > 1);  // keep at least one oscillator
  }
  addRow_ = rows < kOscillators ? rows : -1;
  add_.setVisible(addRow_ >= 0);
  add_.setButtonText("+  Add oscillator   " + juce::String(rows) + "/" + juce::String(kOscillators));
  resized();
  repaint();
}

void PatchPanel::layOutKnobs(std::vector<std::unique_ptr<Knob>>& knobs, juce::Rectangle<int> row) {
  for (auto& knob : knobs) {
    knob->setBounds(row.removeFromLeft(kKnobWidth).withHeight(kKnobHeight));
    row.removeFromLeft(kKnobGap);
  }
}

void PatchPanel::resized() {
  auto area = content();
  area.removeFromTop(4);

  // Four columns along the signal path, with what's left over shared out
  // as gaps between them.
  const int filterWidth = knobsWidth(4);
  const int lfoWidth = juce::jmax(knobsWidth(4), lfoWave_.preferredWidth() + kKnobGap + knobsWidth(2));
  const int spare = area.getWidth() - kSlotWidth - 2 * filterWidth - lfoWidth;
  const int gap = juce::jmax(palette::gap, spare / 3);

  auto oscillators = area.removeFromLeft(kSlotWidth);
  area.removeFromLeft(gap);
  auto filter = area.removeFromLeft(filterWidth);
  area.removeFromLeft(gap);
  auto amp = area.removeFromLeft(filterWidth);
  area.removeFromLeft(gap);
  auto lfo = area;

  oscillatorTitle_ = oscillators.removeFromTop(kSectionTitleHeight);
  const auto rowArea = [&oscillators](int row) {
    return oscillators.withTrimmedTop(row * (kRowHeight + kRowGap)).withHeight(kRowHeight);
  };
  for (auto& slot : slots_) {
    if (slot.row < 0) {
      continue;
    }
    auto row = rowArea(slot.row);
    row.removeFromLeft(kNumberWidth + 6);
    // Waves and the remove button line up with the dials, below the captions.
    const auto controls = row.withTrimmedTop(kRowHeight - kOscDial);
    slot.wave->setBounds(row.removeFromLeft(slot.wave->preferredWidth())
                             .withY(controls.getCentreY() - WavePicker::kHeight / 2)
                             .withHeight(WavePicker::kHeight));
    row.removeFromLeft(6);
    for (auto& knob : slot.knobs) {
      knob->setBounds(row.removeFromLeft(knob->preferredSize().getWidth()));
      row.removeFromLeft(kSlotKnobGap);
    }
    slot.remove.setBounds(row.removeFromRight(kRemoveWidth).withY(controls.getCentreY() - kRemoveWidth / 2).withHeight(kRemoveWidth));
  }
  if (addRow_ >= 0) {
    add_.setBounds(rowArea(addRow_).withSizeKeepingCentre(kSlotWidth, 36));
  }

  const auto stack = [this](juce::Rectangle<int> column, std::size_t top, std::size_t bottom) {
    for (std::size_t i : {top, bottom}) {
      auto& section = sections_[i];
      section.titleArea = column.removeFromTop(kSectionTitleHeight);
      layOutKnobs(section.knobs, column.removeFromTop(kKnobHeight));
      column.removeFromTop(palette::gap);
    }
  };
  stack(filter, 0, 1);
  stack(amp, 2, 3);

  auto lfoHeader = lfo.removeFromTop(kSectionTitleHeight);
  keySync_.setBounds(lfoHeader.removeFromRight(72).reduced(0, 1));
  lfoTitle_ = lfoHeader;
  auto timing = lfo.removeFromTop(kKnobHeight);
  lfoWave_.setBounds(timing.removeFromLeft(lfoWave_.preferredWidth())
                         .withTrimmedTop(kKnobHeight - 40)
                         .withSizeKeepingCentre(lfoWave_.preferredWidth(), WavePicker::kHeight));
  timing.removeFromLeft(kKnobGap);
  layOutKnobs(lfoTiming_, timing);
  lfo.removeFromTop(palette::gap);
  layOutKnobs(lfoDepths_, lfo.removeFromTop(kKnobHeight));
}

void PatchPanel::paint(juce::Graphics& g) {
  Card::paint(g);
  g.setFont(palette::font(11.0f));
  g.setColour(palette::muted);
  g.drawText("OSCILLATORS", oscillatorTitle_, juce::Justification::centredLeft);
  g.drawText("LFO", lfoTitle_, juce::Justification::centredLeft);
  for (const auto& section : sections_) {
    g.drawText(section.title.toUpperCase(), section.titleArea, juce::Justification::centredLeft);
  }

  // Each oscillator row's number, beside its dials.
  g.setFont(palette::monoFont(12.0f));
  for (int s = 0; s < kOscillators; ++s) {
    const auto& slot = slots_[static_cast<std::size_t>(s)];
    if (slot.row >= 0) {
      const auto row = juce::Rectangle<int>(oscillatorTitle_.getX(),
                                            oscillatorTitle_.getBottom() + slot.row * (kRowHeight + kRowGap) +
                                                kRowHeight - kOscDial,
                                            kNumberWidth, kOscDial);
      g.drawText(juce::String(s + 1), row, juce::Justification::centredLeft);
    }
  }
}

}  // namespace polysynth::app
