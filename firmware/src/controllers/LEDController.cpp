#include "controllers/LEDController.h"
#include "Config.h"

namespace {
constexpr unsigned long kSpinnerStepMs = 60;
constexpr unsigned long kBlinkStepMs = 300;
}  // namespace

LEDController::LEDController()
    : ring_(Config::LED_COUNT, Config::PIN_LED_DATA,
            NEO_GRB + NEO_KHZ800) {}

void LEDController::fillAll(unsigned long color) {
  for (int i = 0; i < ring_.numPixels(); i++) {
    ring_.setPixelColor(i, color);
  }
}

unsigned long LEDController::toNeoColor(unsigned long color) {
  int r = (color >> 16) & 0xFF;
  int g = (color >> 8) & 0xFF;
  int b = color & 0xFF;
  return ring_.Color(r, g, b);
}

void LEDController::begin() {
  pinMode(Config::PIN_LED_LS, OUTPUT);
  isPowered_ = true;  // force the write below
  setPower(false);

  ring_.begin();
  ring_.setBrightness(Config::LED_BRIGHTNESS);
  ring_.show();
}

void LEDController::setPower(bool enabled) {
  if (enabled == isPowered_) {
    return;
  }

  isPowered_ = enabled;
  const bool level = (enabled == Config::POWER_SWITCH_ACTIVE_HIGH);
  digitalWrite(Config::PIN_LED_LS, level ? HIGH : LOW);
  delay(10);
}

void LEDController::setSolid(unsigned long color) {
  mode_ = Mode::Solid;
  color_ = toNeoColor(color);
  setPower(true);
  fillAll(color_);
  ring_.show();
}

void LEDController::startSpinner(unsigned long color) {
  mode_ = Mode::Spinner;
  color_ = toNeoColor(color);
  spinnerIndex_ = 0;
  firstStep_ = true;
  setPower(true);
}

void LEDController::startBlink(unsigned long color) {
  mode_ = Mode::Blink;
  color_ = toNeoColor(color);
  blinkOn_ = false;
  firstStep_ = true;
  setPower(true);
}

void LEDController::update() {
  const unsigned long now = millis();
  switch (mode_) {
    case Mode::Spinner:
      updateSpinner(now);
      break;
    case Mode::Blink:
      updateBlink(now);
      break;
    default:
      break;
  }
}

void LEDController::updateSpinner(unsigned long now) {
  if (!firstStep_ && (now - lastStepMs_) < kSpinnerStepMs) {
    return;
  }
  firstStep_ = false;
  lastStepMs_ = now;

  fillAll(0);
  ring_.setPixelColor(spinnerIndex_, color_);
  ring_.show();

  spinnerIndex_++;
  if (spinnerIndex_ >= ring_.numPixels()) {
    spinnerIndex_ = 0;
  }
}

void LEDController::updateBlink(unsigned long now) {
  if (!firstStep_ && (now - lastStepMs_) < kBlinkStepMs) {
    return;
  }
  firstStep_ = false;
  lastStepMs_ = now;

  blinkOn_ = !blinkOn_;
  fillAll(blinkOn_ ? color_ : 0);
  ring_.show();
}

void LEDController::off() {
  mode_ = Mode::Off;
  fillAll(0);
  ring_.show();
  setPower(false);
}
