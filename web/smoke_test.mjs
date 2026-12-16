// node web/smoke_test.mjs [path/to/polysynth.wasm]
//
// Checks the WebAssembly build without a browser. Run by CI after the build.
// 1. Calls the module's exports directly the way the worklet does (no
//    imports, fixed memory): plays a C major triad in 128-sample blocks and
//    checks the detector reads it back.
// 2. Runs worklet.js itself, with stand-ins for the AudioWorklet globals
//    and only what an AudioWorkletGlobalScope offers (no TextDecoder), and
//    checks its messages.
import { readFileSync } from "node:fs";
import assert from "node:assert/strict";
import vm from "node:vm";

const path = process.argv[2] ?? "build/wasm/web/polysynth.wasm";
const module = new WebAssembly.Module(readFileSync(path));
assert.deepEqual(WebAssembly.Module.imports(module), [], "the module must not need any imports");

const { exports: ps } = new WebAssembly.Instance(module, {});
ps._initialize();

const sampleRate = 48000;
const block = 128;
assert.equal(ps.ps_init(sampleRate), 1);

const text = (pointer) => {
  const bytes = new Uint8Array(ps.memory.buffer, pointer);
  return new TextDecoder().decode(bytes.subarray(0, bytes.indexOf(0)));
};

// Parameters come from the core's table.
const params = Array.from({ length: ps.ps_param_count() }, (_, i) => ({
  id: text(ps.ps_param_id(i)),
  min: ps.ps_param_min(i),
  max: ps.ps_param_max(i),
  value: ps.ps_param(i),
}));
const cutoff = params.find((p) => p.id === "cutoff");
assert.ok(cutoff && cutoff.min === 20 && cutoff.max === 20000, "cutoff parameter");

// Play C4 E4 G4 for a second.
for (const note of [60, 64, 67]) ps.ps_note_on(note, 0.8);
const audio = new Float32Array(ps.memory.buffer, ps.ps_buffer(), block);
let peak = 0;
for (let done = 0; done < sampleRate; done += block) {
  ps.ps_process(block);
  for (const x of audio) peak = Math.max(peak, Math.abs(x));
  ps.ps_analyze(block);
}

const notes = Array.from({ length: ps.ps_note_count() }, (_, i) => ps.ps_note_midi(i));
const readout = text(ps.ps_readout());
const scope = new Float32Array(ps.memory.buffer, ps.ps_scope_frame(), ps.ps_scope_points());

assert.ok(peak > 0.05 && peak <= 1, `output level ${peak}`);
assert.deepEqual(notes, [60, 64, 67]);
assert.equal(readout, "C");
assert.equal(ps.ps_chord_quality(), 0);
assert.equal(ps.ps_scope_points(), 512);
assert.ok(Math.max(...scope.map(Math.abs)) > 0.5, "scope trace is scaled up");
assert.ok(ps.ps_scope_periods() >= 4, "scope locked to whole repeats of the chord");

console.log(`module ok: ${params.length} params, notes ${notes.join(" ")}, readout "${readout}", peak ${peak.toFixed(2)}`);

// --- 2. worklet.js --------------------------------------------------------

const sent = [];
const registered = {};
class AudioWorkletProcessor {
  constructor() {
    this.port = { postMessage: (message) => sent.push(message), onmessage: null };
  }
}
// A fresh context has the JavaScript built-ins but nothing from the web
// platform (no TextDecoder), much like an AudioWorkletGlobalScope.
const workletScope = vm.createContext({
  AudioWorkletProcessor,
  registerProcessor: (name, processor) => (registered[name] = processor),
  sampleRate,
});
vm.runInContext(readFileSync(new URL("./worklet.js", import.meta.url), "utf8"), workletScope);

const processor = new registered.polysynth({ processorOptions: { module } });
const ready = sent.find((m) => m.type === "ready");
assert.ok(ready, `no ready message: ${JSON.stringify(sent)}`);
assert.equal(ready.params.length, params.length);
assert.equal(ready.params.find((p) => p.id === "voices").integer, true);
assert.equal(ready.params.find((p) => p.id === "cutoff").logScale, true);

for (const note of [57, 60, 64]) processor.port.onmessage({ data: { type: "noteOn", note, velocity: 0.8 } });
const output = [new Float32Array(block), new Float32Array(block)];
for (let done = 0; done < sampleRate; done += block) {
  assert.equal(processor.process([[]], [output]), true);
}
const frames = sent.filter((m) => m.type === "frame");
const last = frames.at(-1);
assert.ok(frames.length >= 55 && frames.length <= 65, `${frames.length} frames in a second`);
assert.deepEqual(output[0], output[1], "every output channel gets the synth");
assert.deepEqual(Array.from(last.notes, (n) => n.midi), [57, 60, 64]);  // Array.from: a host-realm array
assert.equal(last.readout, "Am");
assert.equal(last.scope.length, 512);
assert.equal(last.chroma.length, 12);

console.log(`worklet ok: ${frames.length} frames/s, readout "${last.readout}"`);
