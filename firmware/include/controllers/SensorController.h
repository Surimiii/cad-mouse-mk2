#pragma once

#include <Arduino.h>
#include <Wire.h>
#include "TLx493D_inc.hpp"

class SensorController {
 public:
  SensorController();

  // Powers up and addresses the three sensors. Returns false if any of them
  // did not respond (see sensorsOk() / failedSensorMask()).
  bool begin();
  bool sensorsOk() const;
  // Bit 0 = MAG1, bit 1 = MAG2, bit 2 = MAG3.
  uint8_t failedSensorMask() const;

  // Reads all three sensors. Returns false (and leaves `out` untouched) if any
  // read failed, so callers can skip the frame instead of using bogus zeros.
  bool readRaw(float out[9]);

  void beginCalibration();
  void updateCalibration();
  bool calibrationDone() const;
  int calibrationRestarts() const;

  // Slowly pulls the baseline towards `raw` (time constant
  // Config::BASELINE_RELAX_TAU_S). Call only while the knob is at rest.
  void relaxBaseline(const float raw[9], float dt);
  // Largest absolute deviation of `raw` from the baseline over all channels (mT).
  float maxDeviation(const float raw[9]) const;

  const float* baseline() const;

  // Diagnostic: per-sensor I2C transfer / data-valid status on Serial.
  void printHealth();

 private:
  // 7-bit I2C addresses: default (A0), MAG2 (A1), MAG1 (A2).
  static constexpr uint8_t kAddrDefault = 0x35;
  static constexpr uint8_t kAddrMag2 = 0x22;
  static constexpr uint8_t kAddrMag1 = 0x78;

  bool bringUp(ifx::tlx493d::TLx493D_A2B6& sensor, int pin,
               TLx493D_IICAddressType_t target,
               uint8_t targetAddr7);

  static void powerOff(int pin);
  static void powerOn(int pin);
  void resetCalibrationAccumulators();

  ifx::tlx493d::TLx493D_A2B6 mag1Sensor_;
  ifx::tlx493d::TLx493D_A2B6 mag2Sensor_;
  ifx::tlx493d::TLx493D_A2B6 mag3Sensor_;

  uint8_t failedMask_ = 0;

  bool calibrationActive_ = false;
  bool calibrationDone_ = false;
  int calibrationSamples_ = 0;
  int calibrationRestarts_ = 0;
  unsigned long lastCalibrationSampleMs_ = 0;
  float calibrationSum_[9] = {};
  float calibrationMin_[9] = {};
  float calibrationMax_[9] = {};
  float baseline_[9] = {};
};
