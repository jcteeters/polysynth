#include "synth/adsr.hpp"

#include <algorithm>

namespace polysynth {

namespace {
/// Shortest segment: anything faster clicks.
constexpr float kMinSeconds = 0.001f;
}  // namespace

void Adsr::setSampleRate(double sampleRate) { sampleRate_ = sampleRate; }

void Adsr::setSettings(const AdsrSettings& settings) {
  settings_ = settings;
  settings_.sustain = std::clamp(settings.sustain, 0.0f, 1.0f);
}

float Adsr::perSample(float seconds) const {
  return 1.0f / static_cast<float>(std::max(seconds, kMinSeconds) * sampleRate_);
}

void Adsr::noteOn() { stage_ = Stage::Attack; }

void Adsr::noteOff() {
  if (stage_ != Stage::Idle) stage_ = Stage::Release;
}

void Adsr::reset() {
  stage_ = Stage::Idle;
  level_ = 0.0f;
}

float Adsr::next() {
  switch (stage_) {
    case Stage::Idle:
      break;
    case Stage::Attack:
      level_ += perSample(settings_.attack);
      if (level_ >= 1.0f) {
        level_ = 1.0f;
        stage_ = Stage::Decay;
      }
      break;
    case Stage::Decay: {
      // Moves toward the sustain level from either side, so changing
      // sustain while a note is held glides instead of jumping.
      const float step = perSample(settings_.decay);
      if (level_ > settings_.sustain) {
        level_ = std::max(level_ - step, settings_.sustain);
      } else {
        level_ = std::min(level_ + step, settings_.sustain);
      }
      if (level_ == settings_.sustain) stage_ = Stage::Sustain;
      break;
    }
    case Stage::Sustain:
      if (level_ != settings_.sustain) stage_ = Stage::Decay;
      break;
    case Stage::Release:
      level_ -= perSample(settings_.release);
      if (level_ <= 0.0f) reset();
      break;
  }
  return level_;
}

}  // namespace polysynth
