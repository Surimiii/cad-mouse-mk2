#include "controllers/SensorController.h"

#include <math.h>

#include "Config.h"

using namespace ifx::tlx493d;

namespace {
constexpr unsigned long kCalibrationSampleIntervalMs = 10;
constexpr uint32_t kI2cTimeoutMs = 25;
constexpr int kBringUpAttempts = 4;

bool probeAddress(uint8_t addr) {
  Wire.beginTransmission(addr);
  return Wire.endTransmission() == 0;
}
}  // namespace

bool SensorController::bringUp(TLx493D_A2B6& sensor, int pin,
                               TLx493D_IICAddressType_t target,
                               uint8_t targetAddr7) {
  for (int attempt = 0; attempt < kBringUpAttempts; attempt++) {
    if (attempt > 0) {
      // Retry: power-cycle this sensor so it is back at the default address,
      // and point the library object back at the default address too
      // (setIICAddress updates the object's address even if the write fails).
      powerOff(pin);
      delay(50);
      sensor.setIICAddress(TLx493D_IIC_ADDR_A0_e);
    }
    powerOn(pin);
    delay(5);

    if (!probeAddress(kAddrDefault)) {
      continue;  // not answering at its power-up address
    }
    sensor.begin(true, false, false, true);
    if (target != TLx493D_IIC_ADDR_A0_e) {
      sensor.setIICAddress(target);
      delay(2);
      // Success = answers at the new address and nobody is left on 0x35.
      if (!probeAddress(targetAddr7) || probeAddress(kAddrDefault)) {
        continue;
      }
    }
    if (sensor.readRegisters()) {
      if (attempt > 0) {
        Serial.printf("Sensor at 0x%02X needed %d attempt(s)\n", targetAddr7,
                      attempt + 1);
      }
      return true;
    }
  }
  return false;
}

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
  // After a warm reset (firmware upload, watchdog) the sensors kept their
  // assigned addresses: the enable pull-ups keep them on during reset, and
  // even with VDD switched off they stay alive through the SDA/SCL pull-ups
  // (ESD diodes). Hold both bus lines low while the rails are off so every
  // sensor really resets to its default address; otherwise two sensors can
  // end up sharing one address.
  pinMode(PIN_WIRE0_SDA, OUTPUT);
  pinMode(PIN_WIRE0_SCL, OUTPUT);
  digitalWrite(PIN_WIRE0_SDA, LOW);
  digitalWrite(PIN_WIRE0_SCL, LOW);
  delay(100);
  pinMode(PIN_WIRE0_SDA, INPUT);
  pinMode(PIN_WIRE0_SCL, INPUT);

  Wire.begin();
  Wire.setClock(400000);
  Wire.setTimeout(kI2cTimeoutMs);

  failedMask_ = 0;

  // Note: the original firmware also called
  // setSensitivity(TLx493D_EXTRA_SHORT_RANGE_e), but the A2B6 variant does not
  // support that range: the library rejects it and leaves the sensor in its
  // default range, which is what the gains in Config.h were tuned for.
  // The call is therefore omitted.

  // Bring sensors up one at a time and move each to its own address, checking
  // on the bus that the move really happened (it occasionally does not, which
  // leaves two sensors sharing 0x35). On failure: power-cycle and retry.
  if (!bringUp(mag1Sensor_, Config::PIN_MAG1_LS, TLx493D_IIC_ADDR_A2_e,
               kAddrMag1)) {
    failedMask_ |= 0x01;
  }
  if (!bringUp(mag2Sensor_, Config::PIN_MAG2_LS, TLx493D_IIC_ADDR_A1_e,
               kAddrMag2)) {
    failedMask_ |= 0x02;
  }
  // MAG3 keeps the default address.
  if (!bringUp(mag3Sensor_, Config::PIN_MAG3_LS, TLx493D_IIC_ADDR_A0_e,
               kAddrDefault)) {
    failedMask_ |= 0x04;
  }

  // begin() can report success even when the sensor never answers, and the
  // library's read functions return true on failure (stale data). Check each
  // sensor with a raw I2C transfer, which does report bus errors.
  TLx493D_A2B6* sensors[3] = {&mag1Sensor_, &mag2Sensor_, &mag3Sensor_};
  for (int i = 0; i < 3; i++) {
    bool answered = false;
    for (int attempt = 0; attempt < 3 && !answered; attempt++) {
      answered = sensors[i]->readRegisters();
      if (!answered) delay(5);
    }
    if (!answered) {
      failedMask_ |= (1 << i);
    }
  }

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

void SensorController::printHealth() {
  TLx493D_A2B6* sensors[3] = {&mag1Sensor_, &mag2Sensor_, &mag3Sensor_};
  Serial.print("H");
  for (int i = 0; i < 3; i++) {
    const bool i2cOk = sensors[i]->readRegisters();
    const bool valid = sensors[i]->hasValidData();
    const bool functional = sensors[i]->isFunctional();
    double x = 0, y = 0, z = 0;
    sensors[i]->getMagneticField(&x, &y, &z);
    Serial.printf(",MAG%d i2c=%d valid=%d func=%d B=(%.2f %.2f %.2f)", i + 1,
                  i2cOk, valid, functional, x, y, z);
  }
  Serial.println();

  Serial.print("I2C scan:");
  for (uint8_t addr = 0x08; addr <= 0x7F; addr++) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) {
      Serial.printf(" 0x%02X", addr);
    }
  }
  Serial.printf("  | LS pins MAG1=%d MAG2=%d MAG3=%d\n",
                digitalRead(Config::PIN_MAG1_LS), digitalRead(Config::PIN_MAG2_LS),
                digitalRead(Config::PIN_MAG3_LS));
}
