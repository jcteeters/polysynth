#include "ui/editor.hpp"

#include <bitset>

#include "processor/parameters.hpp"
#include "processor/synth_processor.hpp"
#include "ui/palette.hpp"

namespace polysynth::app {
namespace {

constexpr int kMargin = 20;
constexpr int kHeaderHeight = 40;
constexpr int kKeyboardHeight = 96;
constexpr int kSideWidth = 300;
constexpr int kInputWidth = 180;

}  // namespace

Editor::Editor(SynthProcessor& owner)
    : AudioProcessorEditor(owner),
      processor_(owner),
      input_(*owner.parameters().getParameter(kInputParamId), {"Synth", "Input"}),
      keyboard_(owner.keyboardState()),
      controls_(owner.parameters()) {
  setLookAndFeel(&lookAndFeel_);

  // A new editor starts with the default scope settings; match them.
  processor_.analysis().setScopeSettings(ScopeSettings{});
  scope_.onSettingsChanged = [this](const ScopeSettings& settings) { processor_.analysis().setScopeSettings(settings); };
  for (juce::Component* child : std::initializer_list<juce::Component*>{
           &input_, &scope_, &chord_, &notes_, &keyboard_, &controls_, &spectrum_, &chroma_}) {
    addAndMakeVisible(child);
  }

  setResizable(true, true);
  setResizeLimits(860, 640, 1800, 1200);
  setSize(1080, 760);
  startTimerHz(60);
}

Editor::~Editor() { setLookAndFeel(nullptr); }

void Editor::timerCallback() {
  if (!processor_.analysis().read(snapshot_)) {
    return;
  }
  scope_.setFrame(snapshot_.scope);
  chord_.setResult(snapshot_.chord, snapshot_.readout);
  notes_.setNotes(snapshot_.notes);
  spectrum_.setBands(snapshot_.spectrum);
  chroma_.setChroma(snapshot_.chroma);

  std::bitset<128> detected;
  for (int i = 0; i < snapshot_.notes.count; ++i) {
    const int midi = snapshot_.notes.items[static_cast<std::size_t>(i)].midi;
    if (midi >= 0 && midi < 128) {
      detected.set(static_cast<std::size_t>(midi));
    }
  }
  keyboard_.setDetected(detected);
}

void Editor::paint(juce::Graphics& g) {
  g.fillAll(palette::background);
  auto header = getLocalBounds().reduced(kMargin).removeFromTop(kHeaderHeight);

  g.setColour(palette::foreground);
  g.setFont(palette::font(24.0f, true));
  const auto title = juce::String("PolySynth");
  g.drawText(title, header, juce::Justification::centredLeft);

  const int titleWidth = juce::GlyphArrangement::getStringWidthInt(palette::font(24.0f, true), title);
  g.setColour(palette::muted);
  g.setFont(palette::font(14.0f));
  g.drawText("Polyphonic synth with live chord detection", header.withTrimmedLeft(titleWidth + 16),
             juce::Justification::centredLeft);
  g.drawText("Analyse", header.withTrimmedRight(kInputWidth + 10), juce::Justification::centredRight);
}

void Editor::resized() {
  auto area = getLocalBounds().reduced(kMargin);
  auto header = area.removeFromTop(kHeaderHeight);
  input_.setBounds(header.removeFromRight(kInputWidth).withSizeKeepingCentre(kInputWidth, 30));
  area.removeFromTop(palette::gap);

  // Bottom row first, then the keyboard; the scope row takes the rest.
  auto bottom = area.removeFromBottom(juce::jmax(220, area.getHeight() * 32 / 100));
  area.removeFromBottom(palette::gap);
  keyboard_.setBounds(area.removeFromBottom(kKeyboardHeight));
  area.removeFromBottom(palette::gap);

  auto side = area.removeFromRight(kSideWidth);
  area.removeFromRight(palette::gap);
  scope_.setBounds(area);
  chord_.setBounds(side.removeFromTop(side.getHeight() * 55 / 100));
  side.removeFromTop(palette::gap);
  notes_.setBounds(side);

  const int unit = (bottom.getWidth() - palette::gap * 2) / 10;
  controls_.setBounds(bottom.removeFromLeft(unit * 5));
  bottom.removeFromLeft(palette::gap);
  spectrum_.setBounds(bottom.removeFromLeft(unit * 3));
  bottom.removeFromLeft(palette::gap);
  chroma_.setBounds(bottom);
}

}  // namespace polysynth::app
