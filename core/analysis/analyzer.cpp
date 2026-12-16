#include "analysis/analyzer.hpp"

#include <algorithm>
#include <cmath>

#include "analysis/peaks.hpp"

namespace polysynth {

namespace {
constexpr double kRunsPerSecond = 30.0;
constexpr double kBandLowHz = 30.0;
constexpr double kBandHighHz = 8000.0;
constexpr float kBandFloorDb = -80.0f;
}  // namespace

Analyzer::Analyzer(double sampleRate, std::size_t frameSize)
    : sampleRate_(sampleRate),
      frameSize_(frameSize),
      history_(frameSize * 2, 0.0f),  // room for the scope to look back further than a frame
      frame_(frameSize, 0.0f),
      spectrum_(frameSize) {
  prepare(sampleRate);
}

void Analyzer::prepare(double sampleRate) {
  sampleRate_ = sampleRate;
  hop_ = std::max(1, static_cast<int>(std::lround(sampleRate / kRunsPerSecond)));
  sinceLastRun_ = 0;
  std::fill(history_.begin(), history_.end(), 0.0f);
  writeIndex_ = 0;
  notes_.reset();
  chords_.reset();
  chroma_ = {};
  bands_ = {};
  readout_ = readoutText({}, notes_.notes());
}

void Analyzer::push(const float* in, int n) {
  for (int i = 0; i < n; ++i) {
    history_[writeIndex_] = in[i];
    writeIndex_ = (writeIndex_ + 1) % history_.size();
  }
  sinceLastRun_ += n;
}

bool Analyzer::analyze(const float* in, int n) {
  push(in, n);
  if (sinceLastRun_ < hop_) return false;
  // Carry the overshoot so the rate stays 30/s whatever the block size
  // (capped, so a long gap doesn't cause a burst of runs).
  const int carry = std::min(sinceLastRun_ - hop_, hop_ - 1);
  run();
  sinceLastRun_ = carry;
  return true;
}

void Analyzer::latest(float* out, int n) const {
  const std::size_t size = history_.size();
  const std::size_t count = std::min(static_cast<std::size_t>(std::max(n, 0)), size);
  std::size_t read = (writeIndex_ + size - count) % size;
  for (std::size_t i = 0; i < count; ++i) {
    out[i] = history_[read];
    read = (read + 1) % size;
  }
}

void Analyzer::run() {
  sinceLastRun_ = 0;
  latest(frame_.data(), static_cast<int>(frameSize_));
  spectrum_.compute(frame_.data());

  const auto& magnitudes = spectrum_.magnitudes();
  const DetectedNotes raw = detectNotes(findPeaks(magnitudes.data(), magnitudes.size(), sampleRate_));
  const DetectedNotes& stable = notes_.update(raw);

  chroma_ = chromaOf(stable);
  const int bass = stable.count > 0 ? stable.items[0].midi : -1;
  chords_.update(matchChord(chroma_, bass));
  readout_ = readoutText(chords_.chord(), stable);
  updateBands();
}

float Analyzer::fundamentalHz() const {
  const DetectedNotes& n = notes_.notes();
  const DetectedNote* strongest = nullptr;
  for (int i = 0; i < n.count; ++i) {
    const DetectedNote& note = n.items[static_cast<std::size_t>(i)];
    if (!strongest || note.magnitude > strongest->magnitude) strongest = &note;
  }
  return strongest ? strongest->hz : 0.0f;
}

void Analyzer::updateBands() {
  const auto& magnitudes = spectrum_.magnitudes();
  const double binHz = sampleRate_ / static_cast<double>(spectrum_.fftSize());
  const double ratio = std::pow(kBandHighHz / kBandLowHz, 1.0 / kSpectrumBands);
  double low = kBandLowHz;
  for (int b = 0; b < kSpectrumBands; ++b) {
    const double high = low * ratio;
    const auto first = static_cast<std::size_t>(low / binHz);
    const auto last = std::min(magnitudes.size() - 1, static_cast<std::size_t>(high / binHz));
    float peak = 0.0f;
    for (std::size_t k = first; k <= last; ++k) peak = std::max(peak, magnitudes[k]);
    const float db = 20.0f * std::log10(std::max(peak, 1e-6f));
    bands_[static_cast<std::size_t>(b)] = std::clamp((db - kBandFloorDb) / -kBandFloorDb, 0.0f, 1.0f);
    low = high;
  }
}

}  // namespace polysynth
