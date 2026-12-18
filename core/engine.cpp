#include "engine.hpp"

#include <algorithm>
#include <cmath>

namespace polysynth {

namespace {

/// Parameter changes glide over about this long, so dragging a slider
/// doesn't make zipper noise.
constexpr double kSmoothingSeconds = 0.02;

float dbToGain(float db) { return std::pow(10.0f, db / 20.0f); }

}  // namespace

Engine::Engine(double sampleRate) : detector_(sampleRate) {
  for (std::size_t i = 0; i < kParamCount; ++i) params_[i] = kParamSpecs[i].defaultValue;
  prepare(sampleRate);
}

void Engine::prepare(double sampleRate) {
  sampleRate_ = sampleRate;
  voices_.prepare(sampleRate);
  lfo_.setSampleRate(sampleRate);
  lfo_.reset();
  detector_.prepare(sampleRate);
  voices_.setVoiceLimit(static_cast<int>(param(ParamId::Voices)));
  gainCoefficient_ = static_cast<float>(1.0 - std::exp(-1.0 / (kSmoothingSeconds * sampleRate)));
  chunkCoefficient_ = static_cast<float>(1.0 - std::exp(-kChunk / (kSmoothingSeconds * sampleRate)));
  smoothCutoffLog2_ = std::log2(param(ParamId::Cutoff));
  smoothGain_ = dbToGain(param(ParamId::Gain));
  smoothDrive_ = dbToGain(param(ParamId::Drive));
  chunkRead_ = kChunk;
}

void Engine::noteOn(int note, float velocity) {
  // Key sync restarts the LFO for a new phrase, not for every note of a
  // chord, which would jolt the notes already sounding.
  if (param(ParamId::LfoSync) > 0.5f && !voices_.anyHeld()) lfo_.reset();
  voices_.noteOn(note, std::clamp(velocity, 0.0f, 1.0f));
}

void Engine::noteOff(int note) { voices_.noteOff(note); }

void Engine::allNotesOff() { voices_.allNotesOff(); }

void Engine::setParam(ParamId id, float value) {
  const ParamSpec& s = spec(id);
  if (!std::isfinite(value)) return;
  value = std::clamp(value, s.min, s.max);
  if (s.integer) value = std::round(value);
  params_[static_cast<std::size_t>(id)] = value;
  if (id == ParamId::Voices) voices_.setVoiceLimit(static_cast<int>(value));
}

void Engine::updateSmoothing() {
  const float targetLog2 = std::log2(param(ParamId::Cutoff));
  smoothCutoffLog2_ += chunkCoefficient_ * (targetLog2 - smoothCutoffLog2_);

  for (int slot = 0; slot < kOscillators; ++slot) {
    OscSettings& o = voiceParams_.oscillators[static_cast<std::size_t>(slot)];
    o.on = param(oscParam(slot, OscField::On)) > 0.5f;
    o.waveform = static_cast<Waveform>(static_cast<int>(param(oscParam(slot, OscField::Wave))));
    o.ratio = std::exp2(param(oscParam(slot, OscField::Octave)) + param(oscParam(slot, OscField::Detune)) / 1200.0f);
    o.shape = param(oscParam(slot, OscField::Shape));
    o.level = param(oscParam(slot, OscField::Level));
  }
  voiceParams_.cutoffHz = std::exp2(smoothCutoffLog2_);
  voiceParams_.resonance = param(ParamId::Resonance);
  voiceParams_.envOctaves = param(ParamId::EnvAmount);
  voiceParams_.filterEnvelope = {param(ParamId::FilterAttack), param(ParamId::FilterDecay),
                                 param(ParamId::FilterSustain), param(ParamId::FilterRelease)};
  voiceParams_.ampEnvelope = {param(ParamId::AmpAttack), param(ParamId::AmpDecay), param(ParamId::AmpSustain),
                              param(ParamId::AmpRelease)};

  LfoRouting& lfo = voiceParams_.lfo;
  lfo.value = lfo_.advance(kChunk, param(ParamId::LfoRate), static_cast<LfoWave>(static_cast<int>(param(ParamId::LfoWave))));
  lfo.delaySeconds = param(ParamId::LfoDelay);
  lfo.pitchSemitones = param(ParamId::LfoPitch);
  lfo.filterOctaves = param(ParamId::LfoFilter);
  lfo.ampDepth = param(ParamId::LfoAmp);
  lfo.shapeDepth = param(ParamId::LfoShape);
}

void Engine::process(float* out, int n) {
  while (n > 0) {
    if (chunkRead_ == kChunk) {
      updateSmoothing();
      renderChunk();
      chunkRead_ = 0;
    }
    const int count = std::min(n, kChunk - chunkRead_);
    std::copy_n(chunk_.begin() + chunkRead_, count, out);
    out += count;
    n -= count;
    chunkRead_ += count;
  }
}

void Engine::renderChunk() {
  float* out = chunk_.data();
  chunk_.fill(0.0f);
  voices_.render(out, kChunk, voiceParams_);
  const float targetGain = dbToGain(param(ParamId::Gain));
  const float targetDrive = dbToGain(param(ParamId::Drive));
  for (int i = 0; i < kChunk; ++i) {
    smoothGain_ += gainCoefficient_ * (targetGain - smoothGain_);
    smoothDrive_ += gainCoefficient_ * (targetDrive - smoothDrive_);
    // Soft clip: transparent at normal levels, and a full chord can't
    // exceed [-1, 1] however many voices are playing. Drive pushes the
    // mix harder into it, adding harmonics; dividing by drive^0.6 puts
    // most of the level back, so the knob changes the tone more than the
    // volume (a note and a chord stay within 4 dB of clean; see the tests).
    // At 0 dB both factors are 1: the clean path.
    out[i] = std::tanh(out[i] * smoothGain_ * smoothDrive_) / std::pow(smoothDrive_, 0.6f);
  }
}

}  // namespace polysynth
