#include "synth/voice.hpp"

#include <cmath>

namespace polysynth {

double midiToHz(double note) { return 440.0 * std::exp2((note - 69.0) / 12.0); }

void Voice::prepare(double sampleRate) {
  sampleRate_ = sampleRate;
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
  }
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
  for (std::size_t k = 0; k < oscillators_.size(); ++k)
    if (params.oscillators[k].on) oscillators_[k].setFrequency(noteHz_ * params.oscillators[k].ratio, sampleRate_);

  // The engine calls this once per short control chunk, so the filter
  // envelope moves the cutoff at that rate (the filter clamps the range).
  const float cutoff = params.cutoffHz * std::exp2(params.envOctaves * filterEnvelope_.level());
  filter_.setCutoff(cutoff, params.resonance);

  for (int i = 0; i < n; ++i) {
    float mix = 0.0f;
    for (std::size_t k = 0; k < oscillators_.size(); ++k) {
      const OscSettings& o = params.oscillators[k];
      if (o.on) mix += oscillators_[k].next(o.waveform) * o.level;
    }
    filterEnvelope_.next();
    out[i] += filter_.process(mix) * amp_.next() * velocity_;
    if (!active()) break;
  }
  if (!active()) note_ = -1;
}

}  // namespace polysynth
