#include "ui/chord_readout.hpp"

#include <array>

#include "ui/palette.hpp"

namespace polysynth::app {

juce::String describeChord(const Chord& chord) {
  if (!chord.valid) {
    return {};
  }
  // In ChordQuality order.
  static constexpr std::array<const char*, 10> kQualities{
      "major", "minor", "diminished", "augmented", "sus2", "sus4", "major 7th", "minor 7th", "dominant 7th",
      "half-diminished 7th"};
  static constexpr std::array<const char*, 4> kInversions{"root position", "first inversion", "second inversion",
                                                          "third inversion"};
  const auto quality = static_cast<std::size_t>(chord.quality);
  const auto inversion = static_cast<std::size_t>(juce::jlimit(0, 3, chord.inversion));
  return juce::String(kQualities[quality]) + ", " + kInversions[inversion];
}

void ChordReadout::setResult(const Chord& chord, const Label& readout) {
  const auto name = juce::String::fromUTF8(readout.data());
  const auto detail = describeChord(chord);
  if (name != name_ || detail != detail_) {
    name_ = name;
    detail_ = detail;
    repaint();
  }
}

void ChordReadout::paint(juce::Graphics& g) {
  Card::paint(g);
  auto area = content();
  auto detailArea = area.removeFromBottom(24);

  g.setColour(palette::foreground);
  g.setFont(palette::font(juce::jlimit(32.0f, 96.0f, static_cast<float>(area.getHeight()) * 0.6f), true));
  g.drawFittedText(name_, area, juce::Justification::centred, 1);

  g.setColour(palette::muted);
  g.setFont(palette::font(14.0f));
  g.drawText(detail_, detailArea, juce::Justification::centred);
}

}  // namespace polysynth::app
