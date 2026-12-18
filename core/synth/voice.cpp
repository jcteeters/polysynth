#include "synth/voice.hpp"

#include <algorithm>
#include <cmath>

namespace polysynth {

double midiToHz(double note) { return 440.0 * std::exp2((note - 69.0) / 12.0); }

void Voice::prepare(double sampleRate, std::uint32_t noiseSeed) {
  sampleRate_ = sampleRate;
  for (std::size_t k = 0; k < oscillators_.size(); ++k)
    oscillators_[k].seedNoise(noiseSeed * static_cast<std::uint32_t>(kOscillators) + static_cast<std::uint32_t>(k));
  amp_.setSampleRate(sampleRate);
  filterEnvelope_.setSampleRate(sampleRate);
  filter_.setSampleRate(sampleRate);
  stop();
}

void Voice::start(int note, float velocity, std::uint64_t startOrder) {
  // A silent voice starts its waveform from the beginning. A stolen or
  // retriggered one keeps its phase, and its envelope rises from where it
  // is, so the hand-over has no jump in the waveform or the level.
  if (!active()) {
    for (auto& o : oscillators_) o.resetPhase();
    filter_.reset();
    tremolo_ = 1.0f;
  }
  secondsPlayed_ = 0.0;
  note_ = note;
  noteHz_ = midiToHz(note);
  velocity_ = velocity;
  startOrder_ = startOrder;
  amp_.noteOn();
  filterEnvelope_.noteOn();
}

void Voice::release() {
  amp_.noteOff();
  filterEnvelope_.noteOff();
}

void Voice::stop() {
  amp_.reset();
  filterEnvelope_.reset();
  note_ = -1;
}

void Voice::render(float* out, int n, const VoiceParams& params) {
  if (!active()) return;
  amp_.setSettings(params.ampEnvelope);
  filterEnvelope_.setSettings(params.filterEnvelope);

  // The engine calls this once per short control chunk, so the envelopes
  // and the LFO move pitch, cutoff and shape at that rate (the filter
  // clamps the cutoff's range).
  const LfoRouting& lfo = params.lfo;
  const float fade =
      lfo.delaySeconds > 0.0f ? static_cast<float>(std::min(1.0, secondsPlayed_ / lfo.delaySeconds)) : 1.0f;
  const float mod = lfo.value * fade;
  secondsPlayed_ += n / sampleRate_;

  const double vibrato = std::exp2(lfo.pitchSemitones * mod / 12.0);
  std::array<float, kOscillators> shapes{};
  for (std::size_t k = 0; k < oscillators_.size(); ++k) {
    const OscSettings& o = params.oscillators[k];
    if (!o.on) continue;
    oscillators_[k].setFrequency(noteHz_ * o.ratio * vibrato, sampleRate_);
    shapes[k] = std::clamp(o.shape + lfo.shapeDepth * mod, 0.0f, 1.0f);
  }
  const float cutoff =
      params.cutoffHz * std::exp2(params.envOctaves * filterEnvelope_.level() + lfo.filterOctaves * mod);
  filter_.setCutoff(cutoff, params.resonance);

  // Tremolo dips from full level, and ramps across the chunk so a square
  // LFO doesn't click.
  const float tremoloTarget = 1.0f - lfo.ampDepth * 0.5f * (fade - mod);
  const float tremoloStep = (tremoloTarget - tremolo_) / static_cast<float>(n);

  for (int i = 0; i < n; ++i) {
    float mix = 0.0f;
    for (std::size_t k = 0; k < oscillators_.size(); ++k) {
      const OscSettings& o = params.oscillators[k];
      if (o.on) mix += oscillators_[k].next(o.waveform, shapes[k]) * o.level;
    }
    filterEnvelope_.next();
    tremolo_ += tremoloStep;
    out[i] += filter_.process(mix) * amp_.next() * tremolo_ * velocity_;
    if (!active()) break;
  }
  if (!active()) note_ = -1;
}

}  // namespace polysynth
