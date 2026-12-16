// The PolySynth AudioWorklet processor: runs the WebAssembly core on the
// audio rendering thread.
//
// The page compiles polysynth.wasm and passes the WebAssembly.Module in
// processorOptions.module; it is instantiated here with no imports and a
// fixed-size memory (no SharedArrayBuffer, so no special page headers).
//
// Page -> worklet (port messages):
//   { type: "noteOn", note, velocity }   { type: "noteOff", note }
//   { type: "allNotesOff" }              { type: "param", index, value }
//   { type: "scope", windowSeconds, lock }
//   { type: "source", input }            analyse the audio input (true) or the synth
// Worklet -> page:
//   { type: "ready", params: [...] }     once, with the core's parameter table
//   { type: "frame", ... }               about 60 times a second, see postFrame()
//   { type: "error", message }

const FRAMES_PER_SECOND = 60;

class PolySynthProcessor extends AudioWorkletProcessor {
  constructor(options) {
    super();
    this.alive = true;
    this.analyseInput = false;
    this.blocksPerFrame = Math.max(1, Math.round(sampleRate / 128 / FRAMES_PER_SECOND));
    this.blocksUntilFrame = this.blocksPerFrame;

    try {
      const instance = new WebAssembly.Instance(options.processorOptions.module, {});
      this.ps = instance.exports;
      this.ps._initialize();
      this.ps.ps_init(sampleRate);
    } catch (error) {
      this.alive = false;
      this.port.postMessage({ type: "error", message: String(error) });
      return;
    }

    const memory = this.ps.memory.buffer; // fixed size, so these views never go stale
    this.maxBlock = this.ps.ps_max_block();
    this.buffer = new Float32Array(memory, this.ps.ps_buffer(), this.maxBlock);
    this.spectrum = new Float32Array(memory, this.ps.ps_spectrum(), this.ps.ps_spectrum_bands());
    this.chroma = new Float32Array(memory, this.ps.ps_chroma(), 12);
    this.scopePoints = this.ps.ps_scope_points();
    this.bytes = new Uint8Array(memory);

    this.port.onmessage = (event) => this.handle(event.data);
    this.port.postMessage({ type: "ready", params: this.paramTable() });
  }

  // A NUL-terminated UTF-8 string from the module's memory. (TextDecoder
  // isn't available in an AudioWorklet.)
  text(pointer) {
    const end = this.bytes.indexOf(0, pointer);
    let escaped = "";
    for (let i = pointer; i < end; i++) escaped += "%" + this.bytes[i].toString(16).padStart(2, "0");
    return decodeURIComponent(escaped);
  }

  paramTable() {
    const ps = this.ps;
    return Array.from({ length: ps.ps_param_count() }, (_, i) => ({
      index: i,
      id: this.text(ps.ps_param_id(i)),
      name: this.text(ps.ps_param_name(i)),
      unit: this.text(ps.ps_param_unit(i)),
      min: ps.ps_param_min(i),
      max: ps.ps_param_max(i),
      defaultValue: ps.ps_param_default(i),
      integer: (ps.ps_param_flags(i) & 1) !== 0,
      logScale: (ps.ps_param_flags(i) & 2) !== 0,
    }));
  }

  handle(message) {
    const ps = this.ps;
    switch (message.type) {
      case "noteOn":
        ps.ps_note_on(message.note, message.velocity ?? 0.8);
        break;
      case "noteOff":
        ps.ps_note_off(message.note);
        break;
      case "allNotesOff":
        ps.ps_all_notes_off();
        break;
      case "param":
        ps.ps_set_param(message.index, message.value);
        break;
      case "scope":
        ps.ps_set_scope(message.windowSeconds, message.lock ? 1 : 0);
        break;
      case "source":
        this.analyseInput = Boolean(message.input);
        break;
    }
  }

  process(inputs, outputs) {
    if (!this.alive) return false;
    const ps = this.ps;
    const output = outputs[0];
    const n = Math.min(output[0]?.length ?? 128, this.maxBlock);

    // Render the synth, then copy it to every output channel.
    ps.ps_process(n);
    for (const channel of output) channel.set(this.buffer.subarray(0, n));

    // Analyse the synth (still in the buffer) or the first input channel.
    const input = inputs[0]?.[0];
    if (this.analyseInput) {
      if (input) {
        this.buffer.set(input.subarray(0, n));
        ps.ps_analyze(n);
      }
    } else {
      ps.ps_analyze(n);
    }

    if (--this.blocksUntilFrame <= 0) {
      this.blocksUntilFrame = this.blocksPerFrame;
      this.postFrame();
    }
    return true;
  }

  // Everything the page draws. The arrays are copies (slice), so the page
  // never sees memory the next block overwrites; their buffers are
  // transferred rather than copied again.
  postFrame() {
    const ps = this.ps;
    const scope = new Float32Array(this.ps.memory.buffer, ps.ps_scope_frame(), this.scopePoints).slice();
    const notes = [];
    for (let i = 0; i < ps.ps_note_count(); i++) {
      notes.push({ midi: ps.ps_note_midi(i), hz: ps.ps_note_hz(i), cents: ps.ps_note_cents(i) });
    }
    const spectrum = this.spectrum.slice();
    const chroma = this.chroma.slice();
    this.port.postMessage(
      {
        type: "frame",
        readout: this.text(ps.ps_readout()),
        chord: ps.ps_chord_valid()
          ? { root: ps.ps_chord_root(), quality: ps.ps_chord_quality(), bass: ps.ps_chord_bass(), inversion: ps.ps_chord_inversion() }
          : null,
        notes,
        spectrum,
        chroma,
        scope,
        scopeGain: ps.ps_scope_gain(),
        scopeWindow: ps.ps_scope_window(),
        scopePeriods: ps.ps_scope_periods(),
        voices: ps.ps_active_voices(),
      },
      [scope.buffer, spectrum.buffer, chroma.buffer],
    );
  }
}

registerProcessor("polysynth", PolySynthProcessor);
