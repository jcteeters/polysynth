#include "ui/chroma_view.hpp"

#include "analysis/pitch.hpp"
#include "ui/palette.hpp"

namespace polysynth::app {

void ChromaView::setChroma(const Chroma& chroma) {
  if (chroma != chroma_) {
    chroma_ = chroma;
    repaint();
  }
}

void ChromaView::paint(juce::Graphics& g) {
  Card::paint(g);
  auto area = content().toFloat();
  const auto labels = area.removeFromBottom(16.0f);
  const float presence = ChordSettings{}.presence;
  const float slot = area.getWidth() / 12.0f;

  g.setFont(palette::font(11.0f));
  for (int pc = 0; pc < 12; ++pc) {
    const float level = juce::jlimit(0.0f, 1.0f, chroma_[static_cast<std::size_t>(pc)]);
    const float x = area.getX() + slot * static_cast<float>(pc);
    const auto bar = juce::Rectangle<float>(x + slot * 0.2f, area.getBottom() - level * area.getHeight(), slot * 0.6f,
                                            level * area.getHeight());
    g.setColour(palette::border);
    g.fillRoundedRectangle(juce::Rectangle<float>(x + slot * 0.2f, area.getY(), slot * 0.6f, area.getHeight()), 2.0f);
    g.setColour(level >= presence ? palette::foreground : palette::muted);
    g.fillRoundedRectangle(bar, 2.0f);

    const auto name = pitchClassName(pc);
    g.setColour(palette::muted);
    g.drawText(juce::String(name.data(), name.size()), juce::Rectangle<float>(x, labels.getY(), slot, labels.getHeight()),
               juce::Justification::centred);
  }
}

}  // namespace polysynth::app
