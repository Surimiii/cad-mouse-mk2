#pragma once

#include "MotionMath.h"

class MotionController {
 public:
  void reset();
  void compute(const float raw[9], const float* baseline, float dt, float out[6]);
  bool hasMotionActivity() const;

  // Last frame, for diagnostics: 9 baseline-subtracted sensor channels
  // (MAG1 xyz, MAG2 xyz, MAG3 xyz) and the 6 axes before filtering.
  const float* lastDeltas() const { return deltas_; }
  const float* lastPreFilter() const { return preFilter_; }

 private:
  void computeLegacy(const float y[6], float dt, float out[6]);
  void computeOneEuro(const float y[6], float dt, float out[6]);

  float filt_[6] = {};  // legacy filter state
  MotionMath::OneEuroFilter euro_[6];
  MotionMath::DeadZone dead_[6];
  bool motionActive_ = false;
  float deltas_[9] = {};
  float preFilter_[6] = {};
};
