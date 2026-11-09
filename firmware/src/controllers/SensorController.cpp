#include "controllers/SensorController.h"

#include <math.h>

#include "Config.h"

using namespace ifx::tlx493d;

namespace {
constexpr unsigned long kCalibrationSampleIntervalMs = 10;
constexpr uint32_t kI2cTimeoutMs = 25;
}  // namespace

SensorController::SensorController()
    : mag1Sensor_(Wire, TLx493D_IIC_ADDR_A0_e),
      mag2Sensor_(Wire, TLx493D_IIC_ADDR_A0_e),
      mag3Sensor_(Wire, TLx493D_IIC_ADDR_A0_e) {}

void SensorController::powerOff(int pin) {
  digitalWrite(pin, Config::POWER_SWITCH_ACTIVE_HIGH ? LOW : HIGH);
}

void SensorController::powerOn(int pin) {
  digitalWrite(pin, Config::POWER_SWITCH_ACTIVE_HIGH ? HIGH : LOW);
  delay(5);
}

bool SensorController::begin() {
  pinMode(Config::PIN_MAG1_LS, OUTPUT);
  pinMode(Config::PIN_MAG2_LS, OUTPUT);
  pinMode(Config::PIN_MAG3_LS, OUTPUT);

  // All three sensors share the same default I2C address. Force every rail
  // off, then bring sensors up one-by-one and move each to its own address.
  powerOff(Config::PIN_MAG1_LS);
  powerOff(Config::PIN_MAG2_LS);
  powerOff(Config::PIN_MAG3_LS);
  delay(5);

  Wire.begin();
  Wire.setClock(400000);
  Wire.setTimeout(kI2cTimeoutMs);

  failedMask_ = 0;

  powerOn(Config::PIN_MAG1_LS);
  if (!mag1Sensor_.begin(true, false, false, true) ||
      !mag1Sensor_.setIICAddress(TLx493D_IIC_ADDR_A2_e) ||
      !mag1Sensor_.setSensitivity(TLx493D_EXTRA_SHORT_RANGE_e)) {
    failedMask_ |= 0x01;
  }
  delay(10);

  powerOn(Config::PIN_MAG2_LS);
  if (!mag2Sensor_.begin(true, false, false, true) ||
      !mag2Sensor_.setIICAddress(TLx493D_IIC_ADDR_A1_e) ||
      !mag2Sensor_.setSensitivity(TLx493D_EXTRA_SHORT_RANGE_e)) {
    failedMask_ |= 0x02;
  }
  delay(10);

  powerOn(Config::PIN_MAG3_LS);
  if (!mag3Sensor_.begin(true, false, false, true) ||
      !mag3Sensor_.setSensitivity(TLx493D_EXTRA_SHORT_RANGE_e)) {
    failedMask_ |= 0x04;
  }
  delay(10);

  // A sensor can initialise but still not deliver data (e.g. bad solder joint).
  float probe[9];
  if (failedMask_ == 0 && !readRaw(probe)) {
    delay(10);
    if (!readRaw(probe)) {
      failedMask_ = 0x07;
    }
  }

  return failedMask_ == 0;
}

bool SensorController::sensorsOk() const { return failedMask_ == 0; }

uint8_t SensorController::failedSensorMask() const { return failedMask_; }

bool SensorController::readRaw(float out[9]) {
  double mag1x = 0, mag1y = 0, mag1z = 0, temp1 = 0;
  double mag2x = 0, mag2y = 0, mag2z = 0, temp2 = 0;
  double mag3x = 0, mag3y = 0, mag3z = 0, temp3 = 0;

  if (!mag1Sensor_.getMagneticFieldAndTemperature(&mag1x, &mag1y, &mag1z, &temp1) ||
      !mag2Sensor_.getMagneticFieldAndTemperature(&mag2x, &mag2y, &mag2z, &temp2) ||
      !mag3Sensor_.getMagneticFieldAndTemperature(&mag3x, &mag3y, &mag3z, &temp3)) {
    return false;
  }

  // MAG1 = bottom, MAG2 = top left, MAG3 = top right.
  out[0] = mag1x;
  out[1] = mag1y;
  out[2] = mag1z;
  out[3] = mag2x;
  out[4] = mag2y;
  out[5] = mag2z;
  out[6] = mag3x;
  out[7] = mag3y;
  out[8] = mag3z;
  return true;
}

void SensorController::resetCalibrationAccumulators() {
  calibrationSamples_ = 0;
  for (int i = 0; i < 9; i++) {
    calibrationSum_[i] = 0.0f;
    calibrationMin_[i] = INFINITY;
    calibrationMax_[i] = -INFINITY;
  }
}

void SensorController::beginCalibration() {
  calibrationActive_ = true;
  calibrationDone_ = false;
  calibrationRestarts_ = 0;
  lastCalibrationSampleMs_ = millis();
  resetCalibrationAccumulators();
}

void SensorController::updateCalibration() {
  if (!calibrationActive_) {
    return;
  }

  const unsigned long now = millis();
  if ((now - lastCalibrationSampleMs_) < kCalibrationSampleIntervalMs) {
    return;
  }
  lastCalibrationSampleMs_ = now;

  float raw[9];
  if (!readRaw(raw)) {
    return;  // skip failed samples instead of averaging in zeros
  }

  for (int i = 0; i < 9; i++) {
    calibrationSum_[i] += raw[i];
    if (raw[i] < calibrationMin_[i]) calibrationMin_[i] = raw[i];
    if (raw[i] > calibrationMax_[i]) calibrationMax_[i] = raw[i];
  }

  calibrationSamples_++;
  if (calibrationSamples_ < Config::ZERO_SAMPLES) {
    return;
  }

  // Reject the run if the knob moved while sampling.
  float spread = 0.0f;
  for (int i = 0; i < 9; i++) {
    spread = fmaxf(spread, calibrationMax_[i] - calibrationMin_[i]);
  }
  if (spread > Config::CALIB_MAX_SPREAD_MT &&
      calibrationRestarts_ < Config::CALIB_MAX_RETRIES) {
    calibrationRestarts_++;
    Serial.print("Calibration: knob moved (spread ");
    Serial.print(spread, 2);
    Serial.println(" mT), restarting");
    resetCalibrationAccumulators();
    return;
  }

  for (int i = 0; i < 9; i++) {
    baseline_[i] = calibrationSum_[i] / Config::ZERO_SAMPLES;
  }

  calibrationActive_ = false;
  calibrationDone_ = true;
}

bool SensorController::calibrationDone() const { return calibrationDone_; }

int SensorController::calibrationRestarts() const { return calibrationRestarts_; }

void SensorController::relaxBaseline(const float raw[9], float dt) {
  if (Config::BASELINE_RELAX_TAU_S <= 0.0f || dt <= 0.0f) {
    return;
  }
  const float a = dt / (Config::BASELINE_RELAX_TAU_S + dt);
  for (int i = 0; i < 9; i++) {
    baseline_[i] += a * (raw[i] - baseline_[i]);
  }
}

float SensorController::maxDeviation(const float raw[9]) const {
  float maxDev = 0.0f;
  for (int i = 0; i < 9; i++) {
    maxDev = fmaxf(maxDev, fabsf(raw[i] - baseline_[i]));
  }
  return maxDev;
}

const float* SensorController::baseline() const { return baseline_; }
