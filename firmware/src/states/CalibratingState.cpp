#include "states/CalibratingState.h"

#include <Arduino.h>

#include "Config.h"
#include "Controllers.h"
#include "StateMachine.h"

void CalibratingState::enter() {
  sensorController.beginCalibration();
  motionController.reset();
  ledController.startSpinner(Config::LED_CALIBRATING_COLOR);
}

void CalibratingState::update() {
  inputController.update();
  // Keep the host at rest while calibrating (otherwise the last motion report
  // stays active and the view keeps moving).
  hidController.sendNeutral();
  ledController.update();
  sensorController.updateCalibration();

  if (Config::ENABLE_AXIS_DIAG) {
    static unsigned long lastHealthMs = 0;
    const unsigned long now = millis();
    if (now - lastHealthMs >= 2000) {
      lastHealthMs = now;
      Serial.print("[calib] ");
      sensorController.printHealth();
    }
  }

  if (sensorController.calibrationDone()) {
    stateMachine.changeState(&StateMachine::idleState);
  }
}

void CalibratingState::exit() {}
