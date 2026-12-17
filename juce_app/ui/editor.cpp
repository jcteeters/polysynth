#include "ui/editor.hpp"

#include <bitset>

#include "processor/parameters.hpp"
#include "processor/synth_processor.hpp"
#include "ui/palette.hpp"

namespace polysynth::app {
namespace {

constexpr int kMargin = 20;
constexpr int kHeaderHeight = 40;
constexpr int kStripHeight = 190;
constexpr int kPatchHeight = 250;
constexpr int kInputWidth = 180;

}  // namespace

Editor::Editor(SynthProcessor& owner)
    : AudioProcessorEditor(owner),
      processor_(owner),
      input_(*owner.parameters().getParameter(kInputParamId), {"Synth", "Input"}),
      keyboard_(owner.keyboardState()),
      patch_(owner.parameters()) {
  setLookAndFeel(&lookAndFeel_);

  // A new editor starts with the default scope settings; match them.
  processor_.analysis().setScopeSettings(ScopeSettings{});
  scope_.onSettingsChanged = [this](const ScopeSettings& settings) { processor_.analysis().setScopeSettings(settings); };
  for (juce::Component* child : std::initializer_list<juce::Component*>{
           &input_, &scope_, &spectrum_, &chroma_, &chord_, &notes_, &patch_, &keyboard_}) {
    addAndMakeVisible(child);
  }

  setResizable(true, true);
  setResizeLimits(1000, 640, 1900, 1200);
  setSize(1200, 720);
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

  // The analysis strip: widths in the web page's proportions, 5:3:2:2:2.
  auto strip = area.removeFromTop(kStripHeight);
  const int unit = (strip.getWidth() - palette::gap * 4) / 14;
  for (auto [view, units] : std::initializer_list<std::pair<juce::Component*, int>>{
           {&scope_, 5}, {&spectrum_, 3}, {&chroma_, 2}, {&chord_, 2}}) {
    view->setBounds(strip.removeFromLeft(unit * units));
    strip.removeFromLeft(palette::gap);
  }
  notes_.setBounds(strip);
  area.removeFromTop(palette::gap);

  patch_.setBounds(area.removeFromTop(kPatchHeight));
  area.removeFromTop(palette::gap);
  keyboard_.setBounds(area);
}

}  // namespace polysynth::app
