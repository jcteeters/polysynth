// The WebAssembly module's interface: plain C functions over one Engine.
//
// The module is a bare .wasm (no Emscripten JavaScript glue). The
// AudioWorklet instantiates it and calls these exports directly; arrays are
// read straight out of the module's memory through the pointers returned
// here. Every pointer stays valid for the life of the instance, because
// the memory never grows.
//
// Exports use clang's export_name attribute, so this file needs no
// Emscripten headers.

#include <algorithm>
#include <array>
#include <string_view>

#include "engine.hpp"

#define PS_EXPORT(name) extern "C" __attribute__((export_name(#name)))

namespace {

using polysynth::Engine;
using polysynth::kParamCount;
using polysynth::kParamSpecs;
using polysynth::ParamId;

// Most samples per call; an AudioWorklet render quantum is 128.
constexpr int kMaxBlock = 1024;

struct Instance {
  explicit Instance(double sampleRate) : engine(sampleRate) {}

  Engine engine;
  std::array<float, kMaxBlock> buffer{};  // rendered audio, or input to analyse
  std::array<char, 32> text{};            // scratch for parameter IDs and names
  polysynth::ScopeFrame frame;            // copy of the last scope frame built
};

// The worklet runs one synth, so a single instance avoids handing raw
// object pointers to JavaScript. It lives on the heap, not the stack: the
// analyser's buffers are far larger than the 64 KB stack.
Instance* instance = nullptr;

const polysynth::ParamSpec* specAt(int index) {
  return index >= 0 && index < static_cast<int>(kParamCount) ? &kParamSpecs[static_cast<std::size_t>(index)] : nullptr;
}

const char* copyText(std::string_view text) {
  auto& out = instance->text;
  const std::size_t n = std::min(text.size(), out.size() - 1);
  std::copy_n(text.data(), n, out.data());
  out[n] = '\0';
  return out.data();
}

}  // namespace

// --- Lifetime ---------------------------------------------------------------

/// Creates (or re-creates) the synth at `sampleRate`. Returns 1 on success.
PS_EXPORT(ps_init) int ps_init(double sampleRate) {
  delete instance;
  instance = new Instance(sampleRate);
  return 1;
}

/// The buffer ps_process renders into and ps_analyze reads from.
PS_EXPORT(ps_buffer) float* ps_buffer() { return instance->buffer.data(); }
PS_EXPORT(ps_max_block) int ps_max_block() { return kMaxBlock; }

// --- Synth ------------------------------------------------------------------

PS_EXPORT(ps_note_on) void ps_note_on(int note, float velocity) { instance->engine.noteOn(note, velocity); }
PS_EXPORT(ps_note_off) void ps_note_off(int note) { instance->engine.noteOff(note); }
PS_EXPORT(ps_all_notes_off) void ps_all_notes_off() { instance->engine.allNotesOff(); }
PS_EXPORT(ps_active_voices) int ps_active_voices() { return instance->engine.activeVoices(); }

/// Renders `n` (at most ps_max_block) mono samples into ps_buffer.
PS_EXPORT(ps_process) void ps_process(int n) {
  instance->engine.process(instance->buffer.data(), std::clamp(n, 0, kMaxBlock));
}

// --- Parameters (the same table the JUCE app uses) ---------------------------

PS_EXPORT(ps_param_count) int ps_param_count() { return static_cast<int>(kParamCount); }

PS_EXPORT(ps_set_param) void ps_set_param(int index, float value) {
  if (specAt(index) != nullptr) {
    instance->engine.setParam(static_cast<ParamId>(index), value);
  }
}

PS_EXPORT(ps_param) float ps_param(int index) {
  return specAt(index) != nullptr ? instance->engine.param(static_cast<ParamId>(index)) : 0.0f;
}

/// Stable ID ("cutoff"), display name and unit, as NUL-terminated strings
/// that stay valid until the next call to one of these three.
PS_EXPORT(ps_param_id) const char* ps_param_id(int index) {
  const auto* spec = specAt(index);
  return copyText(spec != nullptr ? spec->id : "");
}
PS_EXPORT(ps_param_name) const char* ps_param_name(int index) {
  const auto* spec = specAt(index);
  return copyText(spec != nullptr ? spec->name : "");
}
PS_EXPORT(ps_param_unit) const char* ps_param_unit(int index) {
  const auto* spec = specAt(index);
  return copyText(spec != nullptr ? spec->unit : "");
}

PS_EXPORT(ps_param_min) float ps_param_min(int index) { return specAt(index) != nullptr ? specAt(index)->min : 0.0f; }
PS_EXPORT(ps_param_max) float ps_param_max(int index) { return specAt(index) != nullptr ? specAt(index)->max : 0.0f; }
PS_EXPORT(ps_param_default) float ps_param_default(int index) {
  return specAt(index) != nullptr ? specAt(index)->defaultValue : 0.0f;
}
/// Bit 0: integer. Bit 1: log scale.
PS_EXPORT(ps_param_flags) int ps_param_flags(int index) {
  const auto* spec = specAt(index);
  return spec == nullptr ? 0 : (spec->integer ? 1 : 0) | (spec->logScale ? 2 : 0);
}

// --- Analysis ---------------------------------------------------------------

/// Feeds the first `n` samples of ps_buffer to the detector: call it after
/// ps_process to analyse the synth, or after copying input there to
/// analyse a microphone. Returns 1 when the results changed.
PS_EXPORT(ps_analyze) int ps_analyze(int n) {
  return instance->engine.analyze(instance->buffer.data(), std::clamp(n, 0, kMaxBlock)) ? 1 : 0;
}

PS_EXPORT(ps_note_count) int ps_note_count() { return instance->engine.getDetectedNotes().count; }

namespace {
const polysynth::DetectedNote* noteAt(int i) {
  const auto& notes = instance->engine.getDetectedNotes();
  return i >= 0 && i < notes.count ? &notes.items[static_cast<std::size_t>(i)] : nullptr;
}
}  // namespace

PS_EXPORT(ps_note_midi) int ps_note_midi(int i) { return noteAt(i) != nullptr ? noteAt(i)->midi : -1; }
PS_EXPORT(ps_note_hz) float ps_note_hz(int i) { return noteAt(i) != nullptr ? noteAt(i)->hz : 0.0f; }
PS_EXPORT(ps_note_cents) float ps_note_cents(int i) { return noteAt(i) != nullptr ? noteAt(i)->cents : 0.0f; }

/// The big readout: a chord name, a single note name, or an em dash (UTF-8).
PS_EXPORT(ps_readout) const char* ps_readout() { return instance->engine.getReadout().data(); }

PS_EXPORT(ps_chord_valid) int ps_chord_valid() { return instance->engine.getChord().valid ? 1 : 0; }
PS_EXPORT(ps_chord_root) int ps_chord_root() { return instance->engine.getChord().root; }
/// ChordQuality: 0 major, 1 minor, 2 dim, 3 aug, 4 sus2, 5 sus4, 6 maj7,
/// 7 min7, 8 dom7, 9 half-diminished 7.
PS_EXPORT(ps_chord_quality) int ps_chord_quality() { return static_cast<int>(instance->engine.getChord().quality); }
PS_EXPORT(ps_chord_bass) int ps_chord_bass() { return instance->engine.getChord().bass; }
PS_EXPORT(ps_chord_inversion) int ps_chord_inversion() { return instance->engine.getChord().inversion; }

PS_EXPORT(ps_spectrum) const float* ps_spectrum() { return instance->engine.getSpectrum().data(); }
PS_EXPORT(ps_spectrum_bands) int ps_spectrum_bands() { return polysynth::kSpectrumBands; }
PS_EXPORT(ps_chroma) const float* ps_chroma() { return instance->engine.getChroma().data(); }

// --- Oscilloscope -------------------------------------------------------------

PS_EXPORT(ps_set_scope) void ps_set_scope(float windowSeconds, int lockToPitch) {
  polysynth::ScopeSettings settings;
  settings.windowSeconds = windowSeconds;
  settings.lockToPitch = lockToPitch != 0;
  instance->engine.setScopeSettings(settings);
}

/// Builds a new frame and returns its ps_scope_points samples. The frame's
/// details below describe the frame built by the last call.
PS_EXPORT(ps_scope_frame) const float* ps_scope_frame() {
  instance->frame = instance->engine.getScopeFrame();
  return instance->frame.samples.data();
}
PS_EXPORT(ps_scope_points) int ps_scope_points() { return polysynth::kScopePoints; }

PS_EXPORT(ps_scope_gain) float ps_scope_gain() { return instance->frame.gain; }
PS_EXPORT(ps_scope_window) float ps_scope_window() { return instance->frame.windowSeconds; }
PS_EXPORT(ps_scope_periods) float ps_scope_periods() { return instance->frame.periods; }
