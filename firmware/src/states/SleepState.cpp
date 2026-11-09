#include "states/SleepState.h"

#include <Arduino.h>

#include "Config.h"
#include "Controllers.h"
#include "StateMachine.h"

void SleepState::enter() {
  ledController.off();
  lastPollMs_ = millis();
}

void SleepState::update() {
  inputController.update();
  hidController.sendNeutral();

  if (inputController.takeActivity()) {
    stateMachine.changeState(&StateMachine::idleState);
    return;
  }

  // Wake on knob motion too, not only on button presses.
  const unsigned long now = millis();
  if (now - lastPollMs_ < Config::SLEEP_POLL_MS) {
    return;
  }
  lastPollMs_ = now;

  float raw[9];
  if (sensorController.readRaw(raw) &&
      sensorController.maxDeviation(raw) > Config::SLEEP_WAKE_THRESHOLD_MT) {
    stateMachine.changeState(&StateMachine::idleState);
  }
}

void SleepState::exit() {}
