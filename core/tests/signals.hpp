#pragma once

// Test signals shared by the analysis tests.

#include <cmath>
#include <initializer_list>
#include <numbers>
#include <vector>

#include "analysis/notes.hpp"
#include "analysis/spectrum.hpp"
#include "engine.hpp"

namespace polysynth::test {

inline constexpr double kSampleRate = 48000.0;
inline constexpr std::size_t kFrame = 8192;

/// A tone made of harmonics: amplitudes[0] is the fundamental.
inline std::vector<float> harmonicTone(double hz, std::initializer_list<double> amplitudes, std::size_t n = kFrame,
                                       double phase = 0.3) {
  std::vector<float> out(n, 0.0f);
  int h = 1;
  for (double a : amplitudes) {
    for (std::size_t i = 0; i < n; ++i)
      out[i] += static_cast<float>(
          a * std::sin(2.0 * std::numbers::pi * hz * h * static_cast<double>(i) / kSampleRate + phase * h));
    ++h;
  }
  return out;
}

inline std::vector<float> mix(std::initializer_list<std::vector<float>> parts) {
  std::vector<float> out(parts.begin()->size(), 0.0f);
  for (const auto& p : parts)
    for (std::size_t i = 0; i < out.size(); ++i) out[i] += p[i];
  return out;
}

/// `notes` held on the real synth, settled for 0.3 s, then one frame.
inline std::vector<float> synthChord(std::initializer_list<int> notes, Waveform waveform = Waveform::Saw,
                                     float cutoff = 4000.0f) {
  Engine e(kSampleRate);
  e.setParam(oscParam(0, OscField::Wave), static_cast<float>(waveform));
  e.setParam(ParamId::Cutoff, cutoff);
  for (int n : notes) e.noteOn(n, 0.8f);
  std::vector<float> out(static_cast<std::size_t>(0.3 * kSampleRate) + kFrame);
  e.process(out.data(), static_cast<int>(out.size()));
  return {out.end() - static_cast<std::ptrdiff_t>(kFrame), out.end()};
}

/// The detection pipeline up to notes, on the last kFrame samples.
inline DetectedNotes notesIn(const std::vector<float>& signal) {
  Spectrum spectrum(kFrame);
  spectrum.compute(signal.data() + (signal.size() - kFrame));
  return detectNotes(findPeaks(spectrum.magnitudes().data(), spectrum.binCount(), kSampleRate));
}

inline std::vector<int> midiOf(const DetectedNotes& notes) {
  std::vector<int> out;
  for (int i = 0; i < notes.count; ++i) out.push_back(notes.items[static_cast<std::size_t>(i)].midi);
  return out;
}

}  // namespace polysynth::test
