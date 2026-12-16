# PolySynth

A polyphonic synthesizer with live note and chord detection and an
oscilloscope. One C++20 DSP core ships two ways: a JUCE desktop app and
plugin (Windows and macOS), and a WebAssembly build that runs in the
browser on [my portfolio site](https://cs-projects-omega.vercel.app/).

Work in progress. See [docs/build-notes.md](docs/build-notes.md) for the
decisions made so far.

## Layout

| Folder | What it is |
|---|---|
| `core/` | The DSP core: synth, analysis, oscilloscope helpers. Plain C++20, no JUCE or platform code. |
| `core/tests/` | GoogleTest suite for the core. |
| `docs/` | Build notes. |

## Build and test the core

Needs CMake 3.25+, Ninja and a C++20 compiler.

```
cmake --preset dev
cmake --build --preset dev
ctest --preset dev
```
