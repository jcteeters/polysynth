#include "synth/voice.hpp"

#include <cmath>

namespace polysynth {

double midiToHz(double note) { return 440.0 * std::exp2((note - 69.0) / 12.0); }

void Voice::prepare(double sampleRate) {
  sampleRate_ = sampleRate;
  envelope_.setSampleRate(sampleRate);
  filter_.setSampleRate(sampleRate);
  stop();
}

void Voice::start(int note, float velocity, std::uint64_t startOrder) {
  // A silent voice starts its waveform from the beginning. A stolen or
  // retriggered one keeps its phase, and its envelope rises from where it
  // is, so the hand-over has no jump in the waveform or the level.
  if (!active()) {
    oscillator_.resetPhase();
    filter_.reset();
  }
  note_ = note;
  velocity_ = velocity;
  startOrder_ = startOrder;
  oscillator_.setFrequency(midiToHz(note), sampleRate_);
  envelope_.noteOn();
}

void Voice::release() { envelope_.noteOff(); }

void Voice::stop() {
  envelope_.reset();
  note_ = -1;
}

void Voice::render(float* out, int n, const VoiceParams& params) {
  if (!active()) return;
  envelope_.setSettings(params.envelope);
  filter_.setCutoff(params.cutoffHz, params.resonance);
  for (int i = 0; i < n; ++i) {
    const float filtered = filter_.process(oscillator_.next(params.waveform));
    out[i] += filtered * envelope_.next() * velocity_;
    if (!active()) break;
  }
  if (!active()) note_ = -1;
}

}  // namespace polysynth
