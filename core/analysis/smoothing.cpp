#include "analysis/smoothing.hpp"

#include <cstring>

namespace polysynth {

namespace {
bool sameChord(const Chord& a, const Chord& b) {
  return a.valid == b.valid && std::strcmp(a.name.data(), b.name.data()) == 0;
}
}  // namespace

const DetectedNotes& NoteTracker::update(const DetectedNotes& raw) {
  std::array<bool, 128> seen{};
  for (int i = 0; i < raw.count; ++i) {
    const DetectedNote& n = raw.items[static_cast<std::size_t>(i)];
    if (n.midi < 0 || n.midi > 127) continue;
    seen[static_cast<std::size_t>(n.midi)] = true;
    states_[static_cast<std::size_t>(n.midi)].last = n;
  }

  stable_.count = 0;
  for (std::size_t midi = 0; midi < states_.size(); ++midi) {
    State& s = states_[midi];
    if (seen[midi]) {
      ++s.hits;
      s.misses = 0;
      if (s.hits >= settings_.onFrames) s.shown = true;
    } else {
      s.hits = 0;
      if (s.shown && ++s.misses >= settings_.offFrames) s.shown = false;
    }
    if (s.shown && stable_.count < kMaxNotes) stable_.items[static_cast<std::size_t>(stable_.count++)] = s.last;
  }
  return stable_;
}

void NoteTracker::reset() {
  states_ = {};
  stable_.count = 0;
}

const Chord& ChordTracker::update(const Chord& candidate) {
  if (!candidate.valid) {
    pendingFrames_ = 0;
    if (shown_.valid && ++emptyFrames_ >= settings_.clearFrames) shown_ = {};
    return shown_;
  }
  emptyFrames_ = 0;
  if (sameChord(candidate, shown_)) {
    shown_ = candidate;  // same reading: keep its details current
    pendingFrames_ = 0;
    return shown_;
  }
  if (sameChord(candidate, pending_)) {
    ++pendingFrames_;
  } else {
    pending_ = candidate;
    pendingFrames_ = 1;
  }
  if (pendingFrames_ >= settings_.changeFrames) {
    shown_ = pending_;
    pendingFrames_ = 0;
  }
  return shown_;
}

void ChordTracker::reset() {
  shown_ = {};
  pending_ = {};
  pendingFrames_ = emptyFrames_ = 0;
}

}  // namespace polysynth
