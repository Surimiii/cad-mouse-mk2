#pragma once

#include "State.h"
#include "states/CalibratingState.h"
#include "states/ErrorState.h"
#include "states/IdleState.h"
#include "states/SleepState.h"

class StateMachine {
 public:
  StateMachine();
  void changeState(State *newState);
  void update();
  bool isIn(const State *state) const { return currentState == state; }

  static IdleState idleState;
  static SleepState sleepState;
  static CalibratingState calibratingState;
  static ErrorState errorState;

 private:
  State *currentState = nullptr;
};

extern StateMachine stateMachine;
