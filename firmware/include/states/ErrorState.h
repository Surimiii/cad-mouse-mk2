#pragma once

#include "State.h"

// Entered when the magnetic sensors do not respond (at boot or after repeated
// read failures). Blinks the ring red and prints a diagnostic over serial.
// Recovery: fix the hardware / config, then replug the device.
class ErrorState : public State {
 public:
  void enter() override;
  void update() override;
  void exit() override;

 private:
  unsigned long lastReportMs_ = 0;
};
