#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "processor/analysis_thread.hpp"
#include "ui/chord_readout.hpp"
#include "ui/chroma_view.hpp"
#include "ui/keyboard_view.hpp"
#include "ui/look_and_feel.hpp"
#include "ui/note_list.hpp"
#include "ui/patch_panel.hpp"
#include "ui/scope_view.hpp"
#include "ui/segmented.hpp"
#include "ui/spectrum_view.hpp"

namespace polysynth::app {

class SynthProcessor;

/// The plugin window. Laid out like the web page, so the whole instrument
/// fits on one screen:
///
///   header                                        [Synth | Input]
///   oscilloscope | spectrum | chroma | chord | notes
///   synth panel (oscillators, filter, envelopes, master)
///   keyboard
///
/// A 60 Hz timer copies the analysis thread's latest snapshot and hands
/// each part to its view.
class Editor final : public juce::AudioProcessorEditor, private juce::Timer {
 public:
  explicit Editor(SynthProcessor& owner);
  ~Editor() override;

  void paint(juce::Graphics& g) override;
  void resized() override;

 private:
  void timerCallback() override;

  LookAndFeel lookAndFeel_;  // declared first so it outlives the components using it
  SynthProcessor& processor_;
  AnalysisSnapshot snapshot_;
  juce::TooltipWindow tooltips_{this};

  Segmented input_;
  ScopeView scope_;
  ChordReadout chord_;
  NoteList notes_;
  KeyboardView keyboard_;
  PatchPanel patch_;
  SpectrumView spectrum_;
  ChromaView chroma_;
};

}  // namespace polysynth::app
