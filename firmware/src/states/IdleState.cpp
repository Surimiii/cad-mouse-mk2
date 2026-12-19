#include "states/IdleState.h"

#include <Arduino.h>

#include "Config.h"
#include "Controllers.h"
#include "MotionMath.h"
#include "StateMachine.h"

namespace {
constexpr float kDefaultDtS = 0.002f;
constexpr float kMinDtS = 0.0002f;
constexpr float kMaxDtS = 0.05f;
}  // namespace

void IdleState::enter() {
  lastUpdateUs_ = 0;
  lastActivityMs_ = millis();
  consecutiveReadFailures_ = 0;
  for (int i = 0; i < 6; i++) {
    lastMotion_[i] = 0.0f;
  }
  // Filters may hold stale state after sleep/calibration.
  motionController.reset();
  ledController.setSolid(Config::LED_IDLE_COLOR);
}

bool IdleState::handleCalibrationRequest() {
  if (inputController.takeCalibrationRequest()) {
    stateMachine.changeState(&StateMachine::calibratingState);
    return true;
  }
  return false;
}

void IdleState::runMotionPipeline(float dt, unsigned long now) {
  const uint16_t buttonBits = inputController.buttonBits();

  float raw[9];
  if (!sensorController.readRaw(raw)) {
    // Skip this frame (a failed read would look like a huge deflection), but
    // still deliver button changes.
    consecutiveReadFailures_++;
    if (consecutiveReadFailures_ >= Config::SENSOR_MAX_CONSECUTIVE_FAILURES) {
      stateMachine.changeState(&StateMachine::errorState);
      return;
    }
    hidController.sendReports(lastMotion_, buttonBits);
    return;
  }
  consecutiveReadFailures_ = 0;

  float motion[6] = {};
  motionController.compute(raw, sensorController.baseline(), dt, motion);

  if (motionController.hasMotionActivity()) {
    lastActivityMs_ = now;
  } else {
    // Knob at rest: let the baseline follow slow drift.
    sensorController.relaxBaseline(raw, dt);
  }

  for (int i = 0; i < 6; i++) {
    lastMotion_[i] = motion[i];
  }

  const bool hidReportSent = hidController.sendReports(motion, buttonBits);
  if (telemetryController.enabled()) {
    telemetryController.publish(motion, buttonBits, hidReportSent);
  }

  if (Config::ENABLE_AXIS_DIAG) {
    static unsigned long lastHealthMs = 0;
    if (now - lastHealthMs >= 1000) {
      lastHealthMs = now;
      sensorController.printHealth();
    }
    static unsigned long lastDiagMs = 0;
    if (now - lastDiagMs >= 40) {
      lastDiagMs = now;
      const float* d = motionController.lastDeltas();
      const float* p = motionController.lastPreFilter();
      Serial.print('D');
      for (int i = 0; i < 9; i++) {
        Serial.print(',');
        Serial.print(d[i], 3);
      }
      for (int i = 0; i < 6; i++) {
        Serial.print(',');
        Serial.print(p[i], 1);
      }
      for (int i = 0; i < 6; i++) {
        Serial.print(',');
        Serial.print(motion[i], 1);
      }
      Serial.println();
    }
  }
}

void IdleState::handleSleepTransition(unsigned long now) {
  const unsigned long inactiveMs = now - lastActivityMs_;
  if (inactiveMs >= Config::IDLE_SLEEP_TIMEOUT_MS) {
    stateMachine.changeState(&StateMachine::sleepState);
  }
}

void IdleState::update() {
  inputController.update();

  if (handleCalibrationRequest()) {
    return;
  }

  const unsigned long now = millis();
  if (inputController.takeActivity()) {
    lastActivityMs_ = now;
  }

  // micros() gives a usable dt: the loop runs every ~1-2 ms, which millis()
  // would quantise to 0 or 1 ms.
  const unsigned long nowUs = micros();
  const float dt = (lastUpdateUs_ == 0)
                       ? kDefaultDtS
                       : MotionMath::clampf((nowUs - lastUpdateUs_) * 1e-6f,
                                            kMinDtS, kMaxDtS);
  lastUpdateUs_ = nowUs;

  runMotionPipeline(dt, now);
  if (stateMachine.isIn(this)) {
    handleSleepTransition(now);
  }
}

void IdleState::exit() {}
