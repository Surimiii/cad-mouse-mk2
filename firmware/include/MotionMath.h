#pragma once

// Pure, hardware-independent helpers used by MotionController.
// Kept header-only and free of Arduino includes so they can be unit-tested on
// the host (see firmware/test).

#include <math.h>

namespace MotionMath {

constexpr float kPi = 3.14159265358979f;

inline float clampf(float v, float lo, float hi) {
  if (v < lo) return lo;
  if (v > hi) return hi;
  return v;
}

// First-order low-pass smoothing factor for a given cutoff frequency.
inline float smoothingAlpha(float cutoffHz, float dt) {
  const float tau = 1.0f / (2.0f * kPi * cutoffHz);
  return 1.0f / (1.0f + tau / dt);
}

// One Euro filter: adaptive low-pass, smooth at rest and responsive when moving.
struct OneEuroFilter {
  float x = 0.0f;
  float dx = 0.0f;
  bool initialized = false;

  void reset() {
    x = 0.0f;
    dx = 0.0f;
    initialized = false;
  }

  float update(float value, float dt, float minCutoff, float beta,
               float dCutoff) {
    if (!initialized || dt <= 0.0f) {
      x = value;
      dx = 0.0f;
      initialized = true;
      return x;
    }
    const float rawDx = (value - x) / dt;
    dx += smoothingAlpha(dCutoff, dt) * (rawDx - dx);
    const float cutoff = minCutoff + beta * fabsf(dx);
    x += smoothingAlpha(cutoff, dt) * (value - x);
    return x;
  }
};

// Dead zone with hysteresis and a smooth (progressive) onset.
//  - engages when |v| > dead * hysteresisRatio
//  - releases when |v| < dead
//  - while engaged the output is sign(v) * (|v| - dead), rescaled so that
//    `limit` still maps to `limit`. There is no jump from 0 to `dead`.
struct DeadZone {
  bool engaged = false;

  void reset() { engaged = false; }

  float apply(float v, float dead, float hysteresisRatio, float limit) {
    const float mag = fabsf(v);
    if (engaged) {
      if (mag < dead) engaged = false;
    } else if (mag > dead * hysteresisRatio) {
      engaged = true;
    }
    if (!engaged) return 0.0f;

    float out = mag - dead;
    if (out < 0.0f) out = 0.0f;
    if (limit > dead) out *= limit / (limit - dead);
    return (v < 0.0f) ? -out : out;
  }
};

}  // namespace MotionMath
