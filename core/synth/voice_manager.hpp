#pragma once

#include <array>
#include <cstdint>

#include "synth/voice.hpp"

namespace polysynth {

inline constexpr int kMaxVoices = 16;

/// A fixed pool of voices: no allocation after construction.
///
/// When every voice is busy, a new note steals one, in this order:
/// 1. a voice already playing the same note (it is retriggered),
/// 2. an idle voice,
/// 3. the quietest voice that is releasing,
/// 4. the oldest voice still held.
class VoiceManager {
 public:
  void prepare(double sampleRate);

  /// How many voices may play at once, 1 to kMaxVoices. Lowering it
  /// releases the voices above the new limit.
  void setVoiceLimit(int limit);
  [[nodiscard]] int voiceLimit() const { return limit_; }

  void noteOn(int note, float velocity);
  void noteOff(int note);
  void allNotesOff();

  /// Adds `n` samples of every sounding voice into `out`.
  void render(float* out, int n, const VoiceParams& params);

  [[nodiscard]] int activeVoices() const;
  [[nodiscard]] bool anyHeld() const;
  [[nodiscard]] const Voice& voice(int index) const { return voices_[static_cast<std::size_t>(index)]; }

 private:
  [[nodiscard]] int chooseVoice(int note) const;

  std::array<Voice, kMaxVoices> voices_{};
  int limit_ = kMaxVoices;
  std::uint64_t notesStarted_ = 0;
};

}  // namespace polysynth
