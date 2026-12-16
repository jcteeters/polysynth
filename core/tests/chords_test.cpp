#include <gtest/gtest.h>

#include <string>

#include "analysis/chords.hpp"
#include "signals.hpp"
#include "synth/voice.hpp"

using namespace polysynth;
using namespace polysynth::test;

namespace {

/// Chroma with the given pitch classes at full strength.
Chroma chromaWith(std::initializer_list<int> pitchClasses) {
  Chroma c{};
  for (int pc : pitchClasses) c[static_cast<std::size_t>(pc)] = 1.0f;
  return c;
}

std::string nameOf(std::initializer_list<int> pitchClasses, int bass) {
  return matchChord(chromaWith(pitchClasses), bass).name.data();
}

/// The whole pipeline on a signal: notes -> chroma -> chord, bass = lowest note.
Chord chordIn(const std::vector<float>& signal) {
  const DetectedNotes notes = notesIn(signal);
  if (notes.count == 0) return {};
  return matchChord(chromaOf(notes), notes.items[0].midi);
}

std::string chordNameIn(const std::vector<float>& signal) {
  const Chord c = chordIn(signal);
  return c.valid ? c.name.data() : "none";
}

/// A tone with bright, slightly irregular harmonics, like a real instrument.
std::vector<float> instrument(int midi) { return harmonicTone(midiToHz(midi), {0.4, 0.3, 0.12, 0.1, 0.05, 0.04}); }

}  // namespace

TEST(Chroma, SumsNotesByPitchClassAndNormalizes) {
  DetectedNotes notes;
  notes.items[0] = {48, 130.8f, 0.0f, 0.2f};
  notes.items[1] = {60, 261.6f, 0.0f, 0.2f};  // C again, an octave up
  notes.items[2] = {64, 329.6f, 0.0f, 0.2f};
  notes.count = 3;
  const Chroma c = chromaOf(notes);
  EXPECT_FLOAT_EQ(c[0], 1.0f);
  EXPECT_FLOAT_EQ(c[4], 0.5f);
  EXPECT_FLOAT_EQ(c[7], 0.0f);
}

TEST(Chords, NamesEveryQualityInRootPosition) {
  EXPECT_EQ(nameOf({0, 4, 7}, 0), "C");
  EXPECT_EQ(nameOf({0, 3, 7}, 0), "Cm");
  EXPECT_EQ(nameOf({0, 3, 6}, 0), "Cdim");
  EXPECT_EQ(nameOf({0, 4, 8}, 0), "Caug");
  EXPECT_EQ(nameOf({0, 2, 7}, 0), "Csus2");
  EXPECT_EQ(nameOf({0, 5, 7}, 0), "Csus4");
  EXPECT_EQ(nameOf({0, 4, 7, 11}, 0), "Cmaj7");
  EXPECT_EQ(nameOf({0, 3, 7, 10}, 0), "Cm7");
  EXPECT_EQ(nameOf({0, 4, 7, 10}, 0), "C7");
  EXPECT_EQ(nameOf({0, 3, 6, 10}, 0), "Cm7b5");
}

TEST(Chords, WorksOnEveryRoot) {
  for (int root = 0; root < 12; ++root) {
    const Chord c = matchChord(chromaWith({root, (root + 3) % 12, (root + 7) % 12}), root);
    ASSERT_TRUE(c.valid);
    EXPECT_EQ(c.root, root);
    EXPECT_EQ(c.quality, ChordQuality::Minor);
  }
  EXPECT_EQ(nameOf({6, 10, 1}, 6), "F#");
  EXPECT_EQ(nameOf({10, 2, 5, 8}, 10), "Bb7");
}

TEST(Chords, DetectsInversionsAsSlashChords) {
  const Chord first = matchChord(chromaWith({0, 4, 7}), 4);
  EXPECT_EQ(std::string(first.name.data()), "C/E");
  EXPECT_EQ(first.root, 0);
  EXPECT_EQ(first.inversion, 1);

  const Chord second = matchChord(chromaWith({0, 4, 7}), 7);
  EXPECT_EQ(std::string(second.name.data()), "C/G");
  EXPECT_EQ(second.inversion, 2);

  const Chord third = matchChord(chromaWith({0, 4, 7, 10}), 10);
  EXPECT_EQ(std::string(third.name.data()), "C7/Bb");
  EXPECT_EQ(third.inversion, 3);
}

TEST(Chords, BreaksSymmetricTiesWithTheBass) {
  EXPECT_EQ(nameOf({0, 4, 8}, 4), "Eaug");     // augmented triads are symmetric
  EXPECT_EQ(nameOf({0, 2, 7}, 7), "Gsus4");    // C D G is Csus2 or Gsus4
  EXPECT_EQ(nameOf({9, 0, 4, 7}, 9), "Am7");   // A C E G
  EXPECT_EQ(nameOf({9, 0, 4, 7}, 0), "Am7/C"); // not C6, which isn't a template
}

TEST(Chords, ToleratesOneExtraNoteButNotMore) {
  EXPECT_EQ(nameOf({0, 2, 4, 7}, 0), "C");  // Cadd9 reads as C
  EXPECT_FALSE(matchChord(chromaWith({0, 1, 2, 4, 7}), 0).valid);
  EXPECT_FALSE(matchChord(chromaWith({0, 4}), 0).valid);  // two notes: no chord
}

TEST(Chords, IgnoresQuietPitchClasses) {
  Chroma c = chromaWith({0, 4, 7});
  c[1] = 0.1f;  // below the presence threshold
  c[2] = 0.1f;
  EXPECT_EQ(std::string(matchChord(c, 0).name.data()), "C");
}

TEST(Readout, ShowsChordNoteOrDash) {
  DetectedNotes none;
  EXPECT_EQ(std::string(readoutText({}, none).data()), "\xE2\x80\x94");
  DetectedNotes octave;
  octave.items[0] = {52, 164.8f, 0.0f, 0.3f};
  octave.items[1] = {64, 329.6f, 0.0f, 0.3f};
  octave.count = 2;
  EXPECT_EQ(std::string(readoutText({}, octave).data()), "E");
}

TEST(ChordPipeline, RecognisesChordsFromInstrumentTones) {
  EXPECT_EQ(chordNameIn(mix({instrument(48), instrument(52), instrument(55)})), "C");
  EXPECT_EQ(chordNameIn(mix({instrument(57), instrument(60), instrument(64)})), "Am");
  EXPECT_EQ(chordNameIn(mix({instrument(43), instrument(59), instrument(62), instrument(65)})), "G7");
  EXPECT_EQ(chordNameIn(mix({instrument(50), instrument(53), instrument(57), instrument(60)})), "Dm7");
}

TEST(ChordPipeline, RecognisesInversionsFromInstrumentTones) {
  EXPECT_EQ(chordNameIn(mix({instrument(52), instrument(55), instrument(60)})), "C/E");
  EXPECT_EQ(chordNameIn(mix({instrument(43), instrument(48), instrument(52)})), "C/G");
  EXPECT_EQ(chordNameIn(mix({instrument(54), instrument(62), instrument(69)})), "D/F#");
}

TEST(ChordPipeline, RecognisesChordsPlayedOnTheSynth) {
  EXPECT_EQ(chordNameIn(synthChord({60, 64, 67})), "C");
  EXPECT_EQ(chordNameIn(synthChord({52, 60, 67})), "C/E");
  EXPECT_EQ(chordNameIn(synthChord({57, 60, 64, 67}, Waveform::Square)), "Am7");
  EXPECT_EQ(chordNameIn(synthChord({50, 53, 56, 60}, Waveform::Triangle)), "Dm7b5");
  EXPECT_EQ(chordNameIn(synthChord({48, 52, 56})), "Caug");
  EXPECT_EQ(chordNameIn(synthChord({55, 60, 62})), "Gsus4");
}
