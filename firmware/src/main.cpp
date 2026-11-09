#include <Arduino.h>

#include "Config.h"
#include "Controllers.h"
#include "StateMachine.h"

InputController inputController;
LEDController ledController;
SensorController sensorController;
MotionController motionController;
HIDController hidController;
TelemetryController telemetryController;

void setup() {
  // Initialize USB HID first
  hidController.begin();

  // Serial is always started so boot/error diagnostics can be read; the
  // high-rate telemetry stream is controlled by Config::ENABLE_TELEMETRY.
  Serial.begin(115200);
  delay(200);

  inputController.begin();
  ledController.begin();
  const bool sensorsOk = sensorController.begin();
  motionController.reset();
  telemetryController.begin();

  if (!sensorsOk) {
    stateMachine.changeState(&StateMachine::errorState);
    return;
  }

  Serial.println("CAD Mouse MK2: sensors OK, calibrating (do not touch the knob)");
  stateMachine.changeState(&StateMachine::calibratingState);
}

void loop() {
  hidController.task();
  stateMachine.update();
}
