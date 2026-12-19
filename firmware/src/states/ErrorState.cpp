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

  // I2C scan: shows which chips answer at all (sensors use 0x35, 0x22, 0x78 /
  // 0x44 depending on their assigned address).
  Serial.print("  I2C scan (POWER_SWITCH_ACTIVE_HIGH=");
  Serial.print(Config::POWER_SWITCH_ACTIVE_HIGH ? "true" : "false");
  Serial.print("):");
  int found = 0;
  for (uint8_t addr = 0x08; addr <= 0x7F; addr++) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) {
      Serial.print(" 0x");
      Serial.print(addr, HEX);
      found++;
    }
  }
  Serial.println(found ? "" : " none");

}

// One-shot: switch each sensor off alone and list the addresses still
// answering, to map address -> sensor (detects two sensors sharing one).
void printAddressMap() {
  const int pins[3] = {Config::PIN_MAG1_LS, Config::PIN_MAG2_LS,
                       Config::PIN_MAG3_LS};
  const int on = Config::POWER_SWITCH_ACTIVE_HIGH ? HIGH : LOW;
  const int off = Config::POWER_SWITCH_ACTIVE_HIGH ? LOW : HIGH;
  auto scan = []() {
    int n = 0;
    for (uint8_t a = 0x08; a <= 0x7F; a++) {
      Wire.beginTransmission(a);
      if (Wire.endTransmission() == 0) {
        Serial.printf(" 0x%02X", a);
        n++;
      }
    }
    if (!n) Serial.print(" none");
    Serial.println();
  };

  for (int i = 0; i < 3; i++) digitalWrite(pins[i], off);
  delay(300);
  Serial.print("  ALL OFF -> answering:");
  scan();

  for (int i = 0; i < 3; i++) {
    for (int j = 0; j < 3; j++) digitalWrite(pins[j], off);
    delay(300);
    digitalWrite(pins[i], on);
    delay(50);
    Serial.printf("  only MAG%d ON -> answering:", i + 1);
    scan();
  }
  for (int i = 0; i < 3; i++) digitalWrite(pins[i], off);
}
}  // namespace

void ErrorState::enter() {
  ledController.startBlink(Config::LED_ERROR_COLOR);
  lastReportMs_ = millis();
  // Give a serial monitor up to 10 s to attach so the one-shot map is seen.
  const unsigned long t0 = millis();
  while (!Serial && millis() - t0 < 10000) {
    ledController.update();
    delay(10);
  }
  delay(500);
  printDiagnostic();
  printAddressMap();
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
