#pragma once

namespace polysynth {

/// Envelope times in seconds and sustain level in [0, 1]. Each time is how
/// long a full-scale (0 to 1) change takes, so segments move at a fixed
/// rate: releasing from half volume takes half the release time.
struct AdsrSettings {
  float attack = 0.005f;
  float decay = 0.2f;
  float sustain = 0.7f;
  float release = 0.3f;
};

/// Linear attack/decay/sustain/release envelope.
///
/// A new note attacks from the current level rather than from zero, so
/// retriggering or stealing a voice never jumps in amplitude.
class Adsr {
 public:
  enum class Stage { Idle, Attack, Decay, Sustain, Release };

  void setSampleRate(double sampleRate);
  void setSettings(const AdsrSettings& settings);

  void noteOn();
  void noteOff();
  void reset();  // straight to silent

  /// The next level in [0, 1].
  float next();

  [[nodiscard]] Stage stage() const { return stage_; }
  [[nodiscard]] float level() const { return level_; }
  [[nodiscard]] bool active() const { return stage_ != Stage::Idle; }

 private:
  [[nodiscard]] float perSample(float seconds) const;

  double sampleRate_ = 48000.0;
  AdsrSettings settings_;
  Stage stage_ = Stage::Idle;
  float level_ = 0.0f;
};

}  // namespace polysynth
