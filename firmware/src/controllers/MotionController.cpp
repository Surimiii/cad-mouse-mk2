#include "controllers/MotionController.h"

#include <math.h>

#include "Config.h"

using MotionMath::clampf;

namespace {
enum RawIndex {
  RAW_MAG1_X = 0,
  RAW_MAG1_Y,
  RAW_MAG1_Z,
  RAW_MAG2_X,
  RAW_MAG2_Y,
  RAW_MAG2_Z,
  RAW_MAG3_X,
  RAW_MAG3_Y,
  RAW_MAG3_Z
};

enum AxisIndex {
  AXIS_TX = 0,
  AXIS_TY,
  AXIS_TZ,
  AXIS_RX,
  AXIS_RY,
  AXIS_RZ
};

constexpr float kSqrt3 = 1.7320508075688772f;

// Physical PCB layout (unit-side equilateral triangle, centroid at origin):
// MAG2 = top left, MAG3 = top right, MAG1 = bottom.
constexpr float kMag1PosX = 0.0f;
constexpr float kMag1PosY = -kSqrt3 / 3.0f;
constexpr float kMag2PosX = -0.5f;
constexpr float kMag2PosY = kSqrt3 / 6.0f;
constexpr float kMag3PosX = 0.5f;
constexpr float kMag3PosY = kSqrt3 / 6.0f;

inline bool isTranslation(int i) { return i < 3; }

inline float axisDead(int i) {
  return isTranslation(i) ? Config::DEAD_T : Config::DEAD_R;
}
}  // namespace

void MotionController::reset() {
  for (int i = 0; i < 6; i++) {
    filt_[i] = 0.0f;
    euro_[i].reset();
    dead_[i].reset();
  }
  motionActive_ = false;
}

void MotionController::compute(const float raw[9], const float* baseline,
                               float dt, float out[6]) {
  // Baseline subtraction converts magnetic deltas around the calibrated rest pose.
  const float mag1x = raw[RAW_MAG1_X] - baseline[RAW_MAG1_X];
  const float mag1y = raw[RAW_MAG1_Y] - baseline[RAW_MAG1_Y];
  const float mag1z = raw[RAW_MAG1_Z] - baseline[RAW_MAG1_Z];
  const float mag2x = raw[RAW_MAG2_X] - baseline[RAW_MAG2_X];
  const float mag2y = raw[RAW_MAG2_Y] - baseline[RAW_MAG2_Y];
  const float mag2z = raw[RAW_MAG2_Z] - baseline[RAW_MAG2_Z];
  const float mag3x = raw[RAW_MAG3_X] - baseline[RAW_MAG3_X];
  const float mag3y = raw[RAW_MAG3_Y] - baseline[RAW_MAG3_Y];
  const float mag3z = raw[RAW_MAG3_Z] - baseline[RAW_MAG3_Z];

  // Translation: average of the three sensors.
  float v[6];
  v[AXIS_TX] = (mag1x + mag2x + mag3x) / 3.0f;
  v[AXIS_TY] = (mag1y + mag2y + mag3y) / 3.0f;
  v[AXIS_TZ] = (mag1z + mag2z + mag3z) / 3.0f;

  // Rx = sqrt(3) * (mag2z + mag3z - 2 * mag1z) / 3   top pair vs bottom sensor
  // Ry = mag3z - mag2z                               right vs left sensor
  v[AXIS_RX] = kSqrt3 * (mag2z + mag3z - 2.0f * mag1z) / 3.0f;
  v[AXIS_RY] = mag3z - mag2z;

  // Rz = sum_i (posXi * magYi - posYi * magXi)       twist around the centroid
  v[AXIS_RZ] = (kMag2PosX * mag2y - kMag2PosY * mag2x) +
               (kMag3PosX * mag3y - kMag3PosY * mag3x) +
               (kMag1PosX * mag1y - kMag1PosY * mag1x);

  // Sign fixes and gains.
  float g[6];
  for (int i = 0; i < 6; i++) {
    const float gain =
        isTranslation(i) ? Config::GAIN_T[i] : Config::GAIN_R[i - 3];
    g[i] = Config::SIGN_AXIS[i] * v[i] * gain;
  }

  // Optional cross-talk compensation (identity by default).
  float y[6];
  for (int i = 0; i < 6; i++) {
    float acc = 0.0f;
    for (int j = 0; j < 6; j++) {
      acc += Config::DECOUPLE[i][j] * g[j];
    }
    y[i] = acc;
    preFilter_[i] = acc;
  }

  for (int i = 0; i < 9; i++) {
    deltas_[i] = raw[i] - baseline[i];
  }

  if (Config::MOTION_LEGACY_FILTER) {
    computeLegacy(y, dt, out);
  } else {
    computeOneEuro(y, dt, out);
  }

  motionActive_ = false;
  for (int i = 0; i < 6; i++) {
    if (out[i] != 0.0f) {
      motionActive_ = true;
    }
  }
}

// Original behaviour: hard dead zone that resets a fixed-tau low-pass.
void MotionController::computeLegacy(const float y[6], float dt, float out[6]) {
  for (int i = 0; i < 6; i++) {
    const float dead = axisDead(i);
    if (fabsf(y[i]) < dead) {
      filt_[i] = 0.0f;
    } else if (Config::SMOOTH_TAU_S <= 0.0f) {
      filt_[i] = y[i];
    } else {
      const float a = dt / (Config::SMOOTH_TAU_S + dt);
      filt_[i] += a * (y[i] - filt_[i]);
    }
    const float limited =
        clampf(filt_[i], -Config::AXIS_LIMIT, Config::AXIS_LIMIT);
    out[i] = (fabsf(limited) < dead) ? 0.0f : limited;
  }
}

// Filter first (removes noise before the gate), then a hysteresis dead zone
// with a progressive onset, then clamp.
void MotionController::computeOneEuro(const float y[6], float dt, float out[6]) {
  for (int i = 0; i < 6; i++) {
    const bool t = isTranslation(i);
    const float filtered = euro_[i].update(
        y[i], dt, t ? Config::ONEEURO_MINCUTOFF_T : Config::ONEEURO_MINCUTOFF_R,
        t ? Config::ONEEURO_BETA_T : Config::ONEEURO_BETA_R,
        Config::ONEEURO_DCUTOFF);
    const float gated = dead_[i].apply(filtered, axisDead(i),
                                       Config::DEAD_HYSTERESIS_RATIO,
                                       Config::AXIS_LIMIT);
    out[i] = clampf(gated, -Config::AXIS_LIMIT, Config::AXIS_LIMIT);
  }
}

bool MotionController::hasMotionActivity() const { return motionActive_; }
