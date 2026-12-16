#pragma once

#include <array>

#include "analysis/notes.hpp"
#include "analysis/pitch.hpp"

namespace polysynth {

/// Energy per pitch class (C = 0 ... B = 11), scaled so the largest is 1.
using Chroma = std::array<float, 12>;

/// Chroma of the detected notes: each note adds its magnitude to its pitch
/// class. Built from notes (after harmonic suppression) rather than raw
/// peaks, so a C's strong 3rd harmonic doesn't add a G that wasn't played.
[[nodiscard]] Chroma chromaOf(const DetectedNotes& notes);

enum class ChordQuality { Major, Minor, Diminished, Augmented, Sus2, Sus4, Major7, Minor7, Dominant7, HalfDiminished7 };

struct Chord {
  bool valid = false;
  int root = -1;           // pitch class
  ChordQuality quality = ChordQuality::Major;
  int bass = -1;           // pitch class of the lowest note
  int inversion = 0;       // 0 root position, 1 third in the bass, 2 fifth, 3 seventh
  Label name{};            // "C", "Am7", "C/E", "G7/B"
};

struct ChordSettings {
  float presence = 0.15f;  // chroma level that counts a pitch class as sounding
  int maxExtraNotes = 1;   // sounding pitch classes allowed outside the chord
};

/// Best-matching chord for a chroma vector and the lowest note sounding.
///
/// Each of the 12 roots x 10 qualities is scored: every chord tone must be
/// present, and the score is the chroma inside the chord minus the chroma
/// outside it. Symmetric chords (augmented, or Csus2 = Gsus4/C) and
/// look-alikes (Am7 = C6) tie on score; ties go to the reading whose root is
/// the bass note. Anything with the bass not on the root is a slash chord.
[[nodiscard]] Chord matchChord(const Chroma& chroma, int bassPitchClass, const ChordSettings& settings = {});

/// "Cm7", "C/E" etc.
[[nodiscard]] Label chordName(int root, ChordQuality quality, int bassPitchClass);

/// What the big readout shows: the chord name; the note name when one
/// pitch class is sounding; otherwise an em dash.
[[nodiscard]] Label readoutText(const Chord& chord, const DetectedNotes& notes);

}  // namespace polysynth
