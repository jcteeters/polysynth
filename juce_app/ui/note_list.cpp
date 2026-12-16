#include "ui/note_list.hpp"

#include "analysis/pitch.hpp"
#include "ui/palette.hpp"

namespace polysynth::app {
namespace {

constexpr int kRowHeight = 20;

bool sameNotes(const DetectedNotes& a, const DetectedNotes& b) {
  if (a.count != b.count) {
    return false;
  }
  for (int i = 0; i < a.count; ++i) {
    const auto& x = a.items[static_cast<std::size_t>(i)];
    const auto& y = b.items[static_cast<std::size_t>(i)];
    // Compare what is displayed, so the list only repaints when it changes.
    if (x.midi != y.midi || juce::roundToInt(x.hz * 10.0f) != juce::roundToInt(y.hz * 10.0f) ||
        juce::roundToInt(x.cents) != juce::roundToInt(y.cents)) {
      return false;
    }
  }
  return true;
}

}  // namespace

void NoteList::setNotes(const DetectedNotes& notes) {
  if (!sameNotes(notes, notes_)) {
    notes_ = notes;
    repaint();
  }
}

void NoteList::paint(juce::Graphics& g) {
  Card::paint(g);
  auto area = content();
  g.setFont(palette::monoFont(13.0f));

  if (notes_.count == 0) {
    g.setColour(palette::muted);
    g.drawText("No notes", area.removeFromTop(kRowHeight), juce::Justification::centredLeft);
    return;
  }
  for (int i = 0; i < notes_.count && area.getHeight() >= kRowHeight; ++i) {
    const auto& note = notes_.items[static_cast<std::size_t>(i)];
    auto row = area.removeFromTop(kRowHeight);
    const int column = row.getWidth() / 3;

    g.setColour(palette::foreground);
    g.drawText(juce::String::fromUTF8(noteLabel(note.midi).data()), row.removeFromLeft(column),
               juce::Justification::centredLeft);
    g.setColour(palette::muted);
    g.drawText(juce::String(note.hz, 1) + " Hz", row.removeFromLeft(column), juce::Justification::centredRight);
    const int cents = juce::roundToInt(note.cents);
    g.drawText((cents > 0 ? "+" : "") + juce::String(cents) + juce::String::fromUTF8("\xc2\xa2"), row,
               juce::Justification::centredRight);
  }
}

}  // namespace polysynth::app
