# Build notes

A running log of decisions and problems, written as the project is built.
The on-page write-up and the README draw on this, so it records what
actually happened.

## Setup

- **Separate repo.** The synth has JUCE, its own Windows/macOS CI and
  GitHub Releases, which would bloat the portfolio site's repo and CI. The
  site only receives the built WebAssembly (`synth.wasm` and the worklet
  script), copied in by `scripts/build-wasm.mjs`.
- **Licence: AGPLv3.** JUCE 9 is dual-licensed AGPLv3 or commercial, so an
  open-source repo under AGPLv3 can ship JUCE builds without a paid licence.
- **Pinned versions.** JUCE 9.0.7, GoogleTest 1.15.2 (the same as the
  site's EKF project), Emscripten 7.0.5 (also the same as the EKF).
- **Windows builds are verified in CI only.** The development machine has
  MinGW g++ but not Visual Studio, so the core and its tests are built
  locally with g++ and the MSVC/JUCE builds run on GitHub Actions. macOS is
  CI-only too.
- **Folder layout.** Headers sit next to their `.cpp` files (`core/synth/`,
  `core/analysis/`, `core/scope/`) with no `src/` or `include/` layers; the
  front ends only include `core/engine.hpp`.
- **Problem: CMake couldn't download GoogleTest on Windows.** The MinGW build
  of CMake has no CA bundle, so the top-level CMakeLists points it at Git's.
  The first version built the path from `$ENV{ProgramFiles}`, whose
  backslashes broke the download script CMake generates; converting it
  with `file(TO_CMAKE_PATH)` fixed it.

## Oscillators

- Saw and square use **PolyBLEP**: each jump is smoothed over the samples on
  either side with a small polynomial, which removes most of the aliasing a
  naive jump creates. The triangle has no jumps and its harmonics fall at
  12 dB/octave, so it is generated directly.
- Measured on a 1137 Hz tone at 48 kHz (the test tone fits exactly in the
  4096-sample window, so harmonics and aliases each land on one bin), the
  power in alias bins drops from −15.5 dB to −31.8 dB for the saw and from
  −17.4 dB to −34.4 dB for the square. The test asserts at least 10 dB.

## Envelope

- Built before the voices so each voice gets a real envelope from its first
  commit, rather than a throwaway on/off gate.
- Linear segments. **Every time is a full-scale (0 to 1) rate**, so
  releasing from half volume takes half the release time. The first version
  made release always last the full release time while attack and decay
  were rates; a test caught the mismatch, and one rule for every segment is
  easier to explain on a slider.
- A new note attacks from the current level, so retriggering or stealing a
  voice never jumps in amplitude. Changing sustain while a key is held
  glides at the decay rate instead of jumping.

## Polyphony

- A fixed `std::array` of 16 voices (the limit can be lowered), so nothing
  is allocated while playing. Each voice is its oscillators → filter →
  amplifier envelope × velocity (see Patch structure), and voices are mixed
  by adding them.
- Voice stealing order: the same note (retrigger it), an idle voice, the
  quietest releasing voice, then the oldest held voice. Taking the quietest
  release first means the steal is usually inaudible; only when every voice
  is held does an old note get cut.
- A stolen voice keeps its oscillator phase and its envelope attacks from
  the current level, so the hand-over doesn't click. Only an idle voice
  restarts its waveform at phase 0.

## Filter

- Each voice runs oscillator → filter → envelope. The filter is Andrew
  Simper's trapezoidal (TPT) state-variable low-pass: it stays stable while
  the cutoff moves, even at full resonance (a test sweeps 50 Hz–20 kHz five
  times a second at Q 20). Coefficients are only recomputed when the cutoff
  or resonance changes, once per block.
- Resonance 0–1 maps to Q 0.5–20 on a log scale; tests check unity gain
  below the cutoff, −3 dB at the cutoff (Butterworth Q), +26 dB peak at
  Q 20, and the 12 dB/octave slope.
- **Problem: the slope test failed at first** (14.1 dB/octave between 4 and
  8 kHz). Not a bug: the bilinear transform puts a zero at Nyquist, so near
  it the digital filter falls faster than the analog one. Measuring the
  slope three to four octaves above a 100 Hz cutoff gives 12 dB.

## Patch structure

- Laid out like a classic analogue polysynth (Prophet-5, Juno): per voice,
  **oscillators → mixer → low-pass filter → amplifier**, with two ADSRs, one
  sweeping the filter cutoff and one shaping the volume, and one LFO.
- **Four oscillator slots** per voice, each with on/off, waveform (sine,
  saw, square, triangle or noise), octave (±2), detune (±50 cents), shape
  and level. The UI "adds" an oscillator by
  turning a free slot on, so the parameter list is fixed: hosts can
  automate every slot and a saved patch restores exactly. A slot's
  frequency is the note's times 2^(octave + cents/1200).
- **Shape** bends each waveform, and at 0 leaves it plain:
  - sine: phase distortion (as on Casio's CZ) squeezes the rise toward a
    saw. Written as −cos from the trough, the slope is zero at both
    joins, so the bent wave has no corners to alias;
  - saw: adds a second saw half a cycle later, up to a saw an octave up
    (the second ramp fills the first's gaps, so the peak stays at 1);
  - square: pulse width from 50% to 5%, offset removed so the filter
    isn't pushed off centre;
  - triangle: moves the peak toward the end of the cycle, into a ramp;
  - noise: a one-pole low-pass darkens it, and a gain of √((2−a)/a) puts
    the lost power back so the level doesn't drop.
- **Noise** is xorshift32 per oscillator, seeded from the voice's index,
  so chords don't play the same noise in every voice and a render is still
  repeatable.
- **One LFO for the whole patch** (as on a Prophet-5 or Juno): sine,
  triangle, saw, square or random (sample and hold), 0.05–20 Hz. It is
  routed by four depth knobs, all 0 by default: pitch (vibrato, up to ±12
  semitones), filter (±4 octaves), amp (tremolo that dips from full level)
  and shape (added to every oscillator's shape, which makes PWM on a
  square).
  - Being global, it keeps every voice in step. Each voice only scales it
    by its own **delay**: a linear fade-in from the note's start.
  - **Key sync** restarts it when a note starts with no other key held,
    so a phrase always begins at the same point but a chord's second note
    doesn't jolt the first.
  - It updates once per control chunk. Pitch, cutoff and shape step at
    that rate, which is inaudible; the tremolo gain ramps across the chunk,
    so a square LFO doesn't click.
- **Filter envelope**: the cutoff is `cutoff × 2^(amount × env)`, with the
  amount in octaves (±6), updated every 32-sample control chunk. The
  filter clamps it to 20 Hz–0.45 × the sample rate.
- **The default patch is a plain saw**: osc 1 only, filter fully open
  (20 kHz, no resonance, no envelope), amp envelope 2 ms attack, full
  sustain, 50 ms release. The volume defaults to −12 dB, not −9: with full
  sustain a four-note square chord at −9 dB drove the `tanh` hard enough to
  add an intermodulation note (a chord test read Am7/Eb).

## Engine API

- `core/engine.hpp` is the one header the front ends include: `noteOn`,
  `noteOff`, `setParam(id, value)`, `process(out, n)`. Analysis getters are
  added with the analysis code.
- `core/params.hpp` is a single table of every parameter (id, label, unit,
  range, default, integer, log scale). The JUCE parameter layout and the web
  knobs are both generated from it, so a range is never defined twice.
- Parameter changes are smoothed (20 ms): master gain per sample, the filter
  cutoff on a log scale every 32-sample control chunk.
- **The engine always renders whole 32-sample chunks** into a small buffer
  and hands them out, so **the output is bit-identical whatever block size
  the host uses**; a test renders the same notes, with the LFO and filter
  envelope moving, as one 4000-sample block and as blocks of 1, 7, 128,
  13, 512 and 3339 samples. At first a short host block re-ran the voice
  setup partway through a chunk, which only stayed identical while the
  per-chunk values happened not to change. A note now starts at the next
  chunk boundary, at most 0.7 ms late.
- The mix goes through `tanh` after the master gain: transparent at normal
  levels, and 16 full-volume squares can't exceed ±1.
- **Drive** (0–24 dB) pushes the mix harder into that `tanh`, squaring the
  waves off, then divides by drive^0.6 to put most of the level back, so
  the knob changes the tone more than the volume. At 0 dB it is the clean
  path. The exponent came from measuring: with √drive a single note got
  5 dB louder at full drive; at 0.6 a note and a four-note chord both stay
  within 4 dB of clean. No single curve does better for both, since a
  squared-off note is louder than a saw at the same peak and a chord
  saturates sooner.

## FFT and spectrum

- **Written from scratch**: iterative radix-2 Cooley–Tukey, in place, in
  `float`. The constructor precomputes twiddles and the bit-reversal
  permutation, so a transform allocates nothing and can run on the audio
  thread (the web build analyses inside the AudioWorklet).
- Tested against a direct double-precision DFT at every size from 1 to
  1024, and for Parseval's energy identity at 4096.
- A real signal goes through the complex FFT with zero imaginary parts.
  Packing two real frames into one complex FFT would halve the cost; at one
  8192-point frame per analysis it isn't needed.
- Periodic Hann window; magnitudes are scaled so a sine of amplitude A reads
  A in its bin (the window's average is 0.5, and a sine puts N/2 into its
  bin).

## Note detection

- **Frame:** 8192 samples (171 ms at 48 kHz), Hann-windowed and zero-padded
  to 16384 before the FFT.
- **Peaks:** local maxima above an absolute floor (−54 dBFS) and 34 dB
  below the strongest, between 25 Hz and 5 kHz. Each is refined with a
  parabola through the log magnitudes of the peak bin and its neighbours.
- **Problem: low notes were up to 3 cents off.** Without padding, B1–D2
  missed the 2-cent test by up to 2.4 cents: they sit only ~10 bins above
  0 Hz, where the parabola fits worst. Zero-padding 2× (finer sampling of
  the same spectrum, no extra resolution) cut the worst error across
  A1–C7 from 2.98 to 0.29 cents. The test now requires 1 cent.
- **Harmonic suppression** (a harmonic sieve, chosen over a harmonic product
  spectrum because HPS finds one fundamental and this needs several):
  peaks are taken lowest first, and a peak within 35 cents of the n-th
  harmonic of a note already found is dropped as that harmonic unless it is
  louder than `2/n` of that note (capped at 1). Louder peaks are real notes,
  so a G4 played over C3 (its 3rd harmonic) still shows.
- **Problem: phantom high notes.** The first version only checked the first
  16 harmonics, and a low saw has strong harmonics up to 5 kHz (C3 × 17 =
  2224 Hz read as C#7). The check now covers every harmonic in range.
- Known limit: a note doubled at an exact octave above a louder note can be
  absorbed as its 2nd harmonic. The pitch class is the same, so chords are
  unaffected.

## Chroma and chords

- **Chroma** is built from the detected notes, not raw peaks: a C's strong
  3rd harmonic would otherwise add a G that nobody played. Normalised so
  the strongest pitch class is 1.
- **Matching:** every root × 10 templates (maj, min, dim, aug, sus2, sus4,
  maj7, m7, 7, m7b5). All chord tones must be present (chroma ≥ 0.15); the
  score is chroma inside the chord minus chroma outside it, with at most one
  extra pitch class (so Cadd9 still reads C). Two notes are not a chord.
- **Ties** are real, not edge cases: augmented triads are symmetric,
  C–D–G is both Csus2 and Gsus4, and A–C–E–G is Am7 (C6 isn't a template).
  The bass note breaks the tie, which is also how a player would name it.
  A bass that isn't the root gives a slash chord and an inversion number.
- **Spelling:** chord-chart names (C#, Eb, F#, Ab, Bb), so a C7 over its
  seventh reads C7/Bb rather than C7/A#. Not key-aware.
- The readout text (chord, single note name, or an em dash) is decided in
  the core so the desktop and web readouts always agree.

## Smoothing and the analyzer

- **Hysteresis, not averaging.** A note joins the list after 2 consecutive
  frames and leaves after 3 misses; the chord label changes only after a
  new reading wins 3 frames in a row and clears after 4 empty frames. At
  30 analyses a second that is ~70–130 ms of lag, and two readings that
  alternate frame by frame never change the label.
- Chords are matched on the *stable* notes, then smoothed again, so the
  readout is calm even while notes attack and decay.
- `Analyzer` owns the history ring buffer and every pipeline buffer, and
  shares nothing with the synth. The web build runs it in the AudioWorklet
  after `process`; the JUCE build runs it on its own thread fed by a FIFO.
  The ring holds two frames so the oscilloscope can read further back.
- `Engine::analyze(in, n)` takes any block size and runs the pipeline about
  30 times a second. **Problem:** with 128-sample blocks it first ran 28
  times a second, because each run discarded the part of the block past
  the 1600-sample hop. The overshoot now carries to the next run.
- Spectrum display: 96 log-spaced bands, 30 Hz–8 kHz, as 0–1 over an 80 dB
  range, so neither UI has to touch the 8193 raw bins.

## Oscilloscope

- Shared by both front ends: `Engine::getScopeFrame()` returns 512 points,
  auto-gained, ready to draw. Called at display rate on the analysis side.
- **Window:** 20 ms by default (the time/div zoom), snapped to a whole number
  of periods of the *lowest* detected note when a pitch is known, so the
  trace starts and ends at the same point of the cycle.
- **Auto-gain** toward 90% of the height (up to 40 dB for a quiet mic),
  fast when the signal gets louder, slow when it gets quieter; light
  smoothing (30%) against the previous frame.
- **Problem: chords wouldn't hold still.** A plain rising-zero-crossing
  trigger was rock solid for single notes and useless for chords. Three
  layers of cause, found one at a time:
  1. A chord crosses zero several times per cycle, and which crossing comes
     last changes every frame. Fix: find crossings on a copy band-passed at
     the lowest note, which marks that note's cycle only.
  2. Still jumping. An equal-tempered chord's *shape* doesn't repeat every
     period of its root: E4 runs 1.26 cycles per C4 cycle. Frames 800
     samples apart are 4 or 5 periods of C4; after 4 periods E is only 0.04
     of a cycle further on, after 5 it is 0.30, so the shape jumped whenever
     the gap was 5. Fix: work out from the detected notes how many root
     periods the chord takes to (nearly) repeat (4 for a major triad, which
     is close to 4:5:6; 10 for a minor), and only move the trigger by whole
     repeats, tracked in absolute sample positions.
  3. Still occasional jumps. A trace showed the Q = 1 band-pass let E and G
     straight through (they're only 1.26× and 1.5× the root), so its
     crossings weren't evenly spaced and sometimes no crossing sat a whole
     repeat after the last trigger. Fix: once locked, *predict* the trigger
     (last trigger + whole repeats, using the measured period, which is
     good to 0.3 cents) and pull it 20% toward the nearest crossing of a
     narrower Q = 6 band-pass: a small phase-locked loop. A bug found on the
     way: crossings at the start of the search region were dropped because
     the noise check couldn't look back past it.
  Result over 2 s of C major at 60 frames/s: mean frame-to-frame change
  0.07 (sine) / 0.11 (saw), against 0.22 / 0.19 locking to the root alone;
  no frame jumps. What's left is the equal-tempered beating itself, which a
  hardware scope shows too. An exact 4:5:6 chord holds completely still.

## Desktop app (JUCE)

- **JUCE 9.0.7** (AGPLv3, the reason this repo is AGPLv3), fetched by CMake
  at a pinned tag. Builds the Standalone app and a VST3 on Windows, plus
  an AU on macOS, as a universal (arm64 + x86_64) binary.
- **No local Windows build.** JUCE 8 dropped MinGW, and the dev machine has
  no Visual Studio, so CI (MSVC) is the Windows build. To catch mistakes
  before pushing, the app's sources are syntax-checked locally with g++
  against the JUCE headers (with MinGW detection switched off); that only
  checks they compile, not that they link or run.
- **Ninja everywhere.** The `windows` and `macos` presets use Ninja instead
  of the Visual Studio and Xcode generators, so they don't break when a CI
  image moves to a newer Visual Studio. On Windows run them from a
  Developer prompt.
- **Two threads, nothing shared but a FIFO.** First a core change: the
  analysis half of `Engine` moved into its own `Detector` class (Analyzer +
  Scope), which `Engine` forwards to, so the web API is unchanged.
  - The audio thread renders the synth (splitting each block at MIDI
    events so notes start on the right sample), reads parameters from
    atomics, and copies its output (or the audio input, if "Analyse:
    Input" is selected) into a lock-free `juce::AbstractFifo`.
  - An analysis thread owns a `Detector`. 60 times a second it drains the
    FIFO, builds a scope frame and publishes a snapshot (notes, chord,
    spectrum, chroma, scope) behind a spin lock that only it and the UI
    take.
  - The editor's 60 Hz timer copies the snapshot if it is new and hands
    each part to its view.
  - `Engine` still owns a `Detector` the app never uses (a few hundred KB);
    keeping the one `Engine` API for both front ends was worth more.
- **Parameters come from the core.** The APVTS layout is built from
  `kParamSpecs`, so IDs, ranges, defaults and log skews match the web
  knobs. Waveforms become choice parameters and oscillator switches become
  bool parameters, so hosts show them by name. The only app-only parameter
  is the analysis source.
- **Audio input.** The input bus is enabled in the Standalone app (so its
  audio settings offer a microphone) and disabled by default in a host, so
  the plugin loads as a plain instrument.
- **UI in the site's palette:** black, white, `#a1a1aa` and `#27272a`, with
  rounded cards. The keyboard shows played keys filled white and detected
  notes as a ring and a dot, so a wrong detection is visible at a glance
  without colour.
- **A knob front panel that fits one screen**, laid out like the web page:
  the analysis strip (scope, spectrum, chroma, chord, notes), then the synth
  panel, then the keyboard. The panel follows the signal path: oscillator
  slots ("Add oscillator" switches the next free slot on as a saw, × turns
  one off), filter and its envelope, amp envelope and master, then the
  LFO. Waveforms are rows of glyph switches, like a hardware synth's wave
  selector. Knobs are rotary `Slider`s drawn by the look and feel: drag up
  or down, double-click to reset, and the one caption shows the label, or
  the value while you turn it.

## WebAssembly module

- **A bare .wasm, no glue.** `web/wasm_api.cpp` wraps one `Engine` in
  plain C functions (`ps_init`, `ps_note_on`, `ps_process`, `ps_analyze`,
  `ps_readout`, `ps_scope_frame`...). It's built with `-sSTANDALONE_WASM
  --no-entry`, and the result imports nothing at all, so the AudioWorklet
  can instantiate it directly with an empty import object. Exports are
  marked with clang's `export_name` attribute, so the file includes no
  Emscripten headers.
- **Fixed memory (8 MB, no growth).** Typed-array views into the module's
  memory never go stale, and no SharedArrayBuffer is needed, so the site
  needs no special COOP/COEP headers. The page compiles the module and
  passes the `WebAssembly.Module` to the worklet in `processorOptions`.
- **One instance, on the heap.** The analyser's buffers are far bigger than
  the 64 KB stack, and a single global instance means no raw object
  pointers are handed to JavaScript.
- **Parameters come from the core here too.** The worklet reads the
  parameter table out of the module (`ps_param_id`, `ps_param_min`...) and
  sends it to the page, so the web knobs can't drift from the JUCE ones.
- **Worklet.** Each 128-sample block it renders the synth, copies it to
  every output channel, then analyses either the synth or the audio input.
  About 60 times a second it builds a scope frame and posts a snapshot
  (notes, chord, spectrum, chroma, scope), transferring the arrays.
  Problem: `TextDecoder` doesn't exist in an AudioWorkletGlobalScope, so C
  strings are decoded with `decodeURIComponent` instead.
- **Size and speed.** 65 KB. In Node, 16 voices plus analysis run 63x
  faster than real time; the slowest block (the one with the FFT) takes
  0.87 ms of its 2.67 ms budget.
- **Smoke test without a browser.** `web/smoke_test.mjs` drives the exports
  (C major in, "C" out), then runs `worklet.js` itself in a Node `vm`
  context with stand-ins for the worklet globals and no web APIs (A minor
  in, "Am" out, ~60 frames a second). CI runs it after the build.
- `scripts/build-wasm.mjs` checks the pinned Emscripten
  (`web/EMSDK_VERSION`), builds, and copies `polysynth.wasm` and
  `worklet.js` into the site's `public/wasm/synth/` with a `build.json`
  recording the commit.
