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
  is allocated while playing. Each voice is oscillator → envelope × velocity,
  and voices are mixed by adding them.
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

## Engine API

- `core/engine.hpp` is the one header the front ends include: `noteOn`,
  `noteOff`, `setParam(id, value)`, `process(out, n)`. Analysis getters are
  added with the analysis code.
- `core/params.hpp` is a single table of every parameter (id, label, unit,
  range, default, integer, log scale). The JUCE parameter layout and the web
  sliders are both generated from it, so a range is never defined twice.
- Parameter changes are smoothed (20 ms): master gain per sample, the filter
  cutoff on a log scale every 32-sample control chunk. The chunk position
  carries across calls, so **the output is bit-identical whatever block size
  the host uses**; a test renders the same notes as one 4000-sample block
  and as blocks of 1, 7, 128, 13, 512 and 3339 samples.
- The mix goes through `tanh` after the master gain: transparent at normal
  levels, and 16 full-volume squares can't exceed ±1.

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
