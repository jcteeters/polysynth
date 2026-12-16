#include <gtest/gtest.h>

#include <cmath>
#include <string>

#include "analysis/pitch.hpp"
#include "signals.hpp"
#include "synth/voice.hpp"

using namespace polysynth;
using namespace polysynth::test;
using Midi = std::vector<int>;

TEST(Pitch, NamesNotesWithOctaves) {
  EXPECT_EQ(std::string(noteLabel(60).data()), "C4");
  EXPECT_EQ(std::string(noteLabel(64).data()), "E4");
  EXPECT_EQ(std::string(noteLabel(61).data()), "C#4");
  EXPECT_EQ(std::string(noteLabel(21).data()), "A0");
  EXPECT_EQ(std::string(noteLabel(70).data()), "Bb4");
  EXPECT_EQ(std::string(noteLabel(108).data()), "C8");
  EXPECT_DOUBLE_EQ(hzToMidi(440.0), 69.0);
  EXPECT_EQ(pitchClassName(-1), "B");
}

TEST(Peaks, InterpolatedPitchIsWithinOneCentAcrossTheRange) {
  // Every note from A1 to C7, each pushed off the bin grid by +17 cents.
  for (int midi = 33; midi <= 96; ++midi) {
    const double hz = midiToHz(midi + 0.17);
    const DetectedNotes notes = notesIn(harmonicTone(hz, {0.5}));
    ASSERT_EQ(notes.count, 1) << "midi " << midi;
    EXPECT_EQ(notes.items[0].midi, midi);
    EXPECT_NEAR(notes.items[0].cents, 17.0, 1.0) << "midi " << midi;
  }
}

TEST(Peaks, IgnoreSilence) {
  EXPECT_EQ(notesIn(std::vector<float>(kFrame, 0.0f)).count, 0);
  EXPECT_EQ(notesIn(harmonicTone(440.0, {0.0005})).count, 0);  // below the -54 dB floor
}

TEST(Notes, HarmonicsOfOneToneAreOneNote) {
  // A bright tone with eight harmonics, some louder than 1/n.
  const auto tone = harmonicTone(midiToHz(45), {0.4, 0.35, 0.2, 0.15, 0.1, 0.08, 0.05, 0.04});
  EXPECT_EQ(midiOf(notesIn(tone)), Midi({45}));
}

TEST(Notes, EverySynthWaveformReadsAsOneNote) {
  for (Waveform w : {Waveform::Sine, Waveform::Saw, Waveform::Square, Waveform::Triangle})
    for (int midi : {36, 48, 57, 69, 81}) {
      EXPECT_EQ(midiOf(notesIn(synthChord({midi}, w))), Midi({midi}))
          << "waveform " << static_cast<int>(w) << " note " << midi;
    }
}

TEST(Notes, FindsEveryNoteOfASynthChord) {
  EXPECT_EQ(midiOf(notesIn(synthChord({60, 64, 67}))), Midi({60, 64, 67}));            // C major, saw
  EXPECT_EQ(midiOf(notesIn(synthChord({48, 52, 55}))), Midi({48, 52, 55}));            // an octave lower
  EXPECT_EQ(midiOf(notesIn(synthChord({57, 60, 64, 67}))), Midi({57, 60, 64, 67}));    // Am7
  EXPECT_EQ(midiOf(notesIn(synthChord({52, 60, 67}, Waveform::Square))), Midi({52, 60, 67}));  // C/E spread
}

TEST(Notes, KeepsALoudNoteThatSitsOnAHarmonic) {
  // G4 is the third harmonic of C3, but played this loud it is a real note.
  const auto chord = mix({harmonicTone(midiToHz(48), {0.4, 0.2, 0.13}), harmonicTone(midiToHz(67), {0.4, 0.2})});
  EXPECT_EQ(midiOf(notesIn(chord)), Midi({48, 67}));
}

TEST(Notes, ReportsCentsForADetunedNote) {
  const DetectedNotes notes = notesIn(harmonicTone(midiToHz(64 - 0.3), {0.4, 0.2, 0.1}));
  ASSERT_EQ(notes.count, 1);
  EXPECT_EQ(notes.items[0].midi, 64);
  EXPECT_NEAR(notes.items[0].cents, -30.0, 2.0);
}
