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
