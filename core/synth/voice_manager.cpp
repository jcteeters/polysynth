#include "synth/voice_manager.hpp"

#include <algorithm>

namespace polysynth {

void VoiceManager::prepare(double sampleRate) {
  for (std::size_t i = 0; i < voices_.size(); ++i) voices_[i].prepare(sampleRate, static_cast<std::uint32_t>(i + 1));
}

void VoiceManager::setVoiceLimit(int limit) {
  limit_ = std::clamp(limit, 1, kMaxVoices);
  for (int i = limit_; i < kMaxVoices; ++i) voices_[static_cast<std::size_t>(i)].release();
}

void VoiceManager::noteOn(int note, float velocity) {
  const int index = chooseVoice(note);
  voices_[static_cast<std::size_t>(index)].start(note, velocity, ++notesStarted_);
}

void VoiceManager::noteOff(int note) {
  for (auto& v : voices_)
    if (v.held() && v.note() == note) v.release();
}

void VoiceManager::allNotesOff() {
  for (auto& v : voices_) v.release();
}

void VoiceManager::render(float* out, int n, const VoiceParams& params) {
  for (auto& v : voices_) v.render(out, n, params);
}

bool VoiceManager::anyHeld() const {
  return std::any_of(voices_.begin(), voices_.end(), [](const Voice& v) { return v.held(); });
}

int VoiceManager::activeVoices() const {
  return static_cast<int>(std::count_if(voices_.begin(), voices_.end(), [](const Voice& v) { return v.active(); }));
}

int VoiceManager::chooseVoice(int note) const {
  int idle = -1, quietestReleasing = -1, oldestHeld = -1;
  for (int i = 0; i < limit_; ++i) {
    const Voice& v = voices_[static_cast<std::size_t>(i)];
    if (v.active() && v.note() == note) return i;
    if (!v.active()) {
      if (idle < 0) idle = i;
    } else if (!v.held()) {
      if (quietestReleasing < 0 || v.level() < voice(quietestReleasing).level()) quietestReleasing = i;
    } else if (oldestHeld < 0 || v.startOrder() < voice(oldestHeld).startOrder()) {
      oldestHeld = i;
    }
  }
  if (idle >= 0) return idle;
  if (quietestReleasing >= 0) return quietestReleasing;
  return oldestHeld;
}

}  // namespace polysynth
