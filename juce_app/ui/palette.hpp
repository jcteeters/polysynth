#pragma once

#include <juce_graphics/juce_graphics.h>

namespace polysynth::app::palette {

// The portfolio site's theme tokens, so the app and the web page match.
inline const juce::Colour background{0xff000000};
inline const juce::Colour foreground{0xffffffff};
inline const juce::Colour muted{0xffa1a1aa};
inline const juce::Colour border{0xff27272a};

inline constexpr float cornerRadius = 12.0f;  // cards
inline constexpr float controlRadius = 8.0f;  // buttons
inline constexpr int gap = 12;                // between cards
inline constexpr int padding = 14;            // inside cards

inline juce::Font font(float height, bool bold = false) {
  return juce::Font(juce::FontOptions(height, bold ? juce::Font::bold : juce::Font::plain));
}

inline juce::Font monoFont(float height) {
  return juce::Font(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), height, juce::Font::plain));
}

}  // namespace polysynth::app::palette
