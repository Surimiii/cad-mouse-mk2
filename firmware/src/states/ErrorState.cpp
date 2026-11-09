#include "states/ErrorState.h"

#include <Arduino.h>

#include "Config.h"
#include "Controllers.h"
#include "StateMachine.h"

namespace {
constexpr unsigned long kReportIntervalMs = 2000;

void printDiagnostic() {
  const uint8_t mask = sensorController.failedSensorMask();
  Serial.print("ERROR: magnetic sensor(s) not responding, mask=0x");
  Serial.print(mask, HEX);
  Serial.print(" (");
  if (mask & 0x01) Serial.print(" MAG1-bottom");
  if (mask & 0x02) Serial.print(" MAG2-top-left");
  if (mask & 0x04) Serial.print(" MAG3-top-right");
  Serial.println(" )");
  Serial.println(
      "  Check solder joints / connectors, and Config::POWER_SWITCH_ACTIVE_HIGH "
      "(AP22816A = true, AP22816B = false). Replug after fixing.");
}
}  // namespace

void ErrorState::enter() {
  ledController.startBlink(Config::LED_ERROR_COLOR);
  lastReportMs_ = millis();
  printDiagnostic();
}

void ErrorState::update() {
  hidController.sendNeutral();
  ledController.update();

  const unsigned long now = millis();
  if (now - lastReportMs_ >= kReportIntervalMs) {
    lastReportMs_ = now;
    printDiagnostic();
  }
}

void ErrorState::exit() {}
