#include "processor/analysis_thread.hpp"

namespace polysynth::app {
namespace {

constexpr int kFifoCapacity = 1 << 16;  // over a second at 48 kHz
constexpr int kChunkSize = 2048;
constexpr double kFrameMs = 1000.0 / 60.0;

}  // namespace

AnalysisThread::AnalysisThread()
    : juce::Thread("PolySynth analysis"),
      fifo_(kFifoCapacity),
      chunk_(kChunkSize),
      windowSeconds_(ScopeSettings{}.windowSeconds),
      lockToPitch_(ScopeSettings{}.lockToPitch) {}

AnalysisThread::~AnalysisThread() { stop(); }

void AnalysisThread::start(double sampleRate) {
  stop();
  fifo_.reset();
  detector_.prepare(sampleRate);
  {
    const juce::SpinLock::ScopedLockType lock(snapshotLock_);
    const auto serial = snapshot_.serial;
    snapshot_ = {};
    snapshot_.serial = serial + 1;  // so the UI clears too
  }
  startThread();
}

void AnalysisThread::stop() { stopThread(1000); }

void AnalysisThread::setScopeSettings(const ScopeSettings& settings) noexcept {
  windowSeconds_.store(settings.windowSeconds);
  lockToPitch_.store(settings.lockToPitch);
}

bool AnalysisThread::read(AnalysisSnapshot& out) {
  const juce::SpinLock::ScopedLockType lock(snapshotLock_);
  if (snapshot_.serial == out.serial) {
    return false;
  }
  out = snapshot_;
  return true;
}

void AnalysisThread::run() {
  while (!threadShouldExit()) {
    for (int n = fifo_.read(chunk_.data(), kChunkSize); n > 0; n = fifo_.read(chunk_.data(), kChunkSize)) {
      detector_.analyze(chunk_.data(), n);
    }
    publish();
    wait(kFrameMs);
  }
}

void AnalysisThread::publish() {
  ScopeSettings settings;
  settings.windowSeconds = windowSeconds_.load();
  settings.lockToPitch = lockToPitch_.load();
  detector_.setScopeSettings(settings);
  const ScopeFrame& frame = detector_.scopeFrame();

  const juce::SpinLock::ScopedLockType lock(snapshotLock_);
  snapshot_.notes = detector_.notes();
  snapshot_.chord = detector_.chord();
  snapshot_.readout = detector_.readout();
  snapshot_.spectrum = detector_.spectrum();
  snapshot_.chroma = detector_.chroma();
  snapshot_.scope = frame;
  ++snapshot_.serial;
}

}  // namespace polysynth::app
