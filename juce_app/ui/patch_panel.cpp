#include "ui/patch_panel.hpp"

#include "processor/parameters.hpp"
#include "ui/palette.hpp"

namespace polysynth::app {
namespace {

constexpr int kSectionTitleHeight = 24;
constexpr int kHeadingHeight = 14;
constexpr int kRowHeight = 36;
constexpr int kNumberWidth = 16;
constexpr int kWaveWidth = 96;
constexpr int kRemoveWidth = 28;
constexpr int kAddWidth = 150;
constexpr int kKnobGap = 8;

const juce::StringArray kWaveforms{"Sine", "Saw", "Square", "Triangle"};
constexpr std::array<OscField, 3> kSlotKnobs{OscField::Octave, OscField::Detune, OscField::Level};

}  // namespace

PatchPanel::PatchPanel(juce::AudioProcessorValueTreeState& parameters) : Card("Synth"), parameters_(parameters) {
  for (int s = 0; s < kOscillators; ++s) {
    auto& slot = slots_[static_cast<std::size_t>(s)];
    slot.wave.addItemList(kWaveforms, 1);
    slot.wave.setTitle("Oscillator " + juce::String(s + 1) + " waveform");
    slot.waveAttachment = std::make_unique<juce::ComboBoxParameterAttachment>(
        *parameters_.getParameter(paramId(oscParam(s, OscField::Wave))), slot.wave);
    addChildComponent(slot.wave);

    for (std::size_t k = 0; k < kSlotKnobs.size(); ++k) {
      slot.knobs[k] = std::make_unique<Knob>(parameters_, oscParam(s, kSlotKnobs[k]), Knob::Caption::None);
      addChildComponent(*slot.knobs[k]);
    }

    slot.remove.setTooltip("Remove oscillator " + juce::String(s + 1));
    slot.remove.onClick = [this, s] { set(oscParam(s, OscField::On), 0.0f); };
    addChildComponent(slot.remove);

    parameters_.addParameterListener(paramId(oscParam(s, OscField::On)), this);
  }

  add_.addItemList(kWaveforms, 1);
  add_.setTitle("Add an oscillator");
  add_.onChange = [this] {
    const int id = add_.getSelectedId();
    add_.setSelectedId(0, juce::dontSendNotification);
    if (id > 0) {
      addOscillator(id - 1);
    }
  };
  addAndMakeVisible(add_);

  const auto section = [this](std::size_t index, const char* title, std::initializer_list<ParamId> ids) {
    auto& s = sections_[index];
    s.title = title;
    for (ParamId id : ids) {
      s.knobs.push_back(std::make_unique<Knob>(parameters_, id));
      addAndMakeVisible(*s.knobs.back());
    }
  };
  section(0, "Filter", {ParamId::Cutoff, ParamId::Resonance, ParamId::EnvAmount});
  section(1, "Master", {ParamId::Gain, ParamId::Voices});
  section(2, "Filter envelope",
          {ParamId::FilterAttack, ParamId::FilterDecay, ParamId::FilterSustain, ParamId::FilterRelease});
  section(3, "Amp envelope", {ParamId::AmpAttack, ParamId::AmpDecay, ParamId::AmpSustain, ParamId::AmpRelease});

  updateSlots();
}

PatchPanel::~PatchPanel() {
  for (int s = 0; s < kOscillators; ++s) {
    parameters_.removeParameterListener(paramId(oscParam(s, OscField::On)), this);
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

void PatchPanel::addOscillator(int waveform) {
  for (int s = 0; s < kOscillators; ++s) {
    if (value(oscParam(s, OscField::On)) > 0.5f) {
      continue;
    }
    // A fresh slot: default tuning and level, the chosen waveform.
    for (OscField field : kSlotKnobs) {
      set(oscParam(s, field), spec(oscParam(s, field)).defaultValue);
    }
    set(oscParam(s, OscField::Wave), static_cast<float>(waveform));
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
    slot.wave.setVisible(on);
    slot.remove.setVisible(on);
    for (auto& knob : slot.knobs) {
      knob->setVisible(on);
    }
  }
  for (auto& slot : slots_) {
    slot.remove.setEnabled(rows > 1);  // keep at least one oscillator
  }
  add_.setEnabled(rows < kOscillators);
  add_.setTextWhenNothingSelected(rows < kOscillators ? "+ Add oscillator" : "All 4 in use");
  resized();
  repaint();
}

void PatchPanel::resized() {
  auto area = content();
  area.removeFromTop(4);

  // Oscillators on the left, the other sections in a 2 x 2 grid on the right.
  auto oscillators = area.removeFromLeft(area.getWidth() * 5 / 12);
  area.removeFromLeft(palette::gap * 2);

  auto title = oscillators.removeFromTop(kSectionTitleHeight);
  add_.setBounds(title.removeFromRight(kAddWidth).reduced(0, 1));
  oscillatorTitle_ = title;
  oscillators.removeFromTop(4);
  columnHeadings_ = oscillators.removeFromTop(kHeadingHeight);
  oscillators.removeFromTop(4);

  for (auto& slot : slots_) {
    if (slot.row < 0) {
      continue;
    }
    auto row = oscillators.withTrimmedTop(slot.row * kRowHeight).withHeight(kRowHeight);
    row.removeFromLeft(kNumberWidth + 8);
    slot.wave.setBounds(row.removeFromLeft(kWaveWidth).withSizeKeepingCentre(kWaveWidth, 26));
    slot.remove.setBounds(row.removeFromRight(kRemoveWidth).withSizeKeepingCentre(kRemoveWidth, 26));
    const int cell = row.getWidth() / static_cast<int>(slot.knobs.size());
    for (auto& knob : slot.knobs) {
      knob->setBounds(row.removeFromLeft(cell).withSizeKeepingCentre(Knob::kNoCaptionSize, Knob::kNoCaptionSize));
    }
  }

  const int columnWidth = (area.getWidth() - palette::gap * 2) / 2;
  const int rowHeight = kSectionTitleHeight + Knob::kHeight + palette::gap;
  for (std::size_t i = 0; i < sections_.size(); ++i) {
    auto& section = sections_[i];
    auto box = juce::Rectangle<int>(area.getX() + static_cast<int>(i % 2) * (columnWidth + palette::gap * 2),
                                    area.getY() + static_cast<int>(i / 2) * rowHeight, columnWidth, rowHeight);
    section.titleArea = box.removeFromTop(kSectionTitleHeight);
    for (auto& knob : section.knobs) {
      knob->setBounds(box.removeFromLeft(Knob::kWidth).withHeight(Knob::kHeight));
      box.removeFromLeft(kKnobGap);
    }
  }
}

void PatchPanel::paint(juce::Graphics& g) {
  Card::paint(g);
  g.setFont(palette::font(11.0f));
  g.setColour(palette::muted);
  g.drawText("OSCILLATORS", oscillatorTitle_, juce::Justification::centredLeft);
  for (const auto& section : sections_) {
    g.drawText(section.title.toUpperCase(), section.titleArea, juce::Justification::centredLeft);
  }

  // Column headings over the slot rows, then each row's number.
  auto headings = columnHeadings_;
  headings.removeFromLeft(kNumberWidth + 8);
  g.drawText("Wave", headings.removeFromLeft(kWaveWidth), juce::Justification::centredLeft);
  headings.removeFromRight(kRemoveWidth);
  const int cell = headings.getWidth() / static_cast<int>(kSlotKnobs.size());
  for (const char* heading : {"Octave", "Detune", "Level"}) {
    g.drawText(heading, headings.removeFromLeft(cell), juce::Justification::centred);
  }

  g.setFont(palette::monoFont(12.0f));
  for (int s = 0; s < kOscillators; ++s) {
    const auto& slot = slots_[static_cast<std::size_t>(s)];
    if (slot.row >= 0) {
      const auto row = juce::Rectangle<int>(columnHeadings_.getX(), columnHeadings_.getBottom() + 4 + slot.row * kRowHeight,
                                            kNumberWidth, kRowHeight);
      g.drawText(juce::String(s + 1), row, juce::Justification::centredLeft);
    }
  }
}

}  // namespace polysynth::app
