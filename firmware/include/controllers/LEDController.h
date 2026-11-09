#pragma once

#include <Adafruit_NeoPixel.h>
#include <Arduino.h>

class LEDController {
 public:
  LEDController();
  void begin();
  void setSolid(unsigned long color);
  void startSpinner(unsigned long color);
  void startBlink(unsigned long color);
  // Advances animations (spinner, blink). Call every loop.
  void update();
  void off();

 private:
  enum class Mode {
    Off,
    Solid,
    Spinner,
    Blink,
  };

  void setPower(bool enabled);
  void fillAll(unsigned long color);
  unsigned long toNeoColor(unsigned long color);
  void updateSpinner(unsigned long now);
  void updateBlink(unsigned long now);

  bool isPowered_ = false;
  Mode mode_ = Mode::Off;
  unsigned long color_ = 0;
  int spinnerIndex_ = 0;
  bool blinkOn_ = false;
  unsigned long lastStepMs_ = 0;
  bool firstStep_ = true;
  Adafruit_NeoPixel ring_;
};
