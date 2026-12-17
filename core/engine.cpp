#include "engine.hpp"

#include <algorithm>
#include <cmath>

namespace polysynth {

namespace {

/// Control-rate chunk: filter cutoff and voice settings are updated every
/// 32 samples (0.7 ms at 48 kHz), whatever block size the host uses.
constexpr int kChunk = 32;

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
  detector_.prepare(sampleRate);
  voices_.setVoiceLimit(static_cast<int>(param(ParamId::Voices)));
  gainCoefficient_ = static_cast<float>(1.0 - std::exp(-1.0 / (kSmoothingSeconds * sampleRate)));
  chunkCoefficient_ = static_cast<float>(1.0 - std::exp(-kChunk / (kSmoothingSeconds * sampleRate)));
  smoothCutoffLog2_ = std::log2(param(ParamId::Cutoff));
  smoothGain_ = dbToGain(param(ParamId::Gain));
  untilNextUpdate_ = 0;
}

void Engine::noteOn(int note, float velocity) { voices_.noteOn(note, std::clamp(velocity, 0.0f, 1.0f)); }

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
    o.level = param(oscParam(slot, OscField::Level));
  }
  voiceParams_.cutoffHz = std::exp2(smoothCutoffLog2_);
  voiceParams_.resonance = param(ParamId::Resonance);
  voiceParams_.envOctaves = param(ParamId::EnvAmount);
  voiceParams_.filterEnvelope = {param(ParamId::FilterAttack), param(ParamId::FilterDecay),
                                 param(ParamId::FilterSustain), param(ParamId::FilterRelease)};
  voiceParams_.ampEnvelope = {param(ParamId::AmpAttack), param(ParamId::AmpDecay), param(ParamId::AmpSustain),
                              param(ParamId::AmpRelease)};
}

void Engine::process(float* out, int n) {
  while (n > 0) {
    if (untilNextUpdate_ == 0) {
      updateSmoothing();
      untilNextUpdate_ = kChunk;
    }
    const int count = std::min(n, untilNextUpdate_);
    renderChunk(out, count);
    out += count;
    n -= count;
    untilNextUpdate_ -= count;
  }
}

void Engine::renderChunk(float* out, int n) {
  std::fill(out, out + n, 0.0f);
  voices_.render(out, n, voiceParams_);
  const float targetGain = dbToGain(param(ParamId::Gain));
  for (int i = 0; i < n; ++i) {
    smoothGain_ += gainCoefficient_ * (targetGain - smoothGain_);
    // Soft clip: transparent at normal levels, and a full chord can't
    // exceed [-1, 1] however many voices are playing.
    out[i] = std::tanh(out[i] * smoothGain_);
  }
}

}  // namespace polysynth
