#pragma once

#include "State.h"

class IdleState : public State {
 public:
  void enter() override;
  void update() override;
  void exit() override;

 private:
  bool handleCalibrationRequest();
  void runMotionPipeline(float dt, unsigned long now);
  void handleSleepTransition(unsigned long now);

  unsigned long lastUpdateUs_ = 0;
  unsigned long lastActivityMs_ = 0;
  int consecutiveReadFailures_ = 0;
  float lastMotion_[6] = {};
};
