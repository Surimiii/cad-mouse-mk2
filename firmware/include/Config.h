#pragma once

#include <Arduino.h>

namespace Config {

// Serial plotter output (Teleplot format). Leave off for normal use: printing
// in the hot loop costs time. Boot/error diagnostics are always printed.
constexpr bool ENABLE_TELEMETRY = false;

// Axis diagnostic stream for firmware/tools/axis_test.py. Prints CSV lines
// "D,<9 sensor deltas mT>,<6 axes before filter>,<6 axes sent>" ~25 times/s.
// Leave off for normal use.
constexpr bool ENABLE_AXIS_DIAG = false;

// Hardware pins (XIAO RP2040)
const int PIN_RIGHT_BTN = D0;
const int PIN_LEFT_BTN = D2;
const int PIN_LED_DATA = D3;
const int PIN_LED_LS = D1;
const int PIN_MAG1_LS = D10;
const int PIN_MAG2_LS = D9;
const int PIN_MAG3_LS = D8;

// Load-switch polarity (U1..U4 on the sensor board).
// AP22816AKEWT-7 = enable active HIGH (default, what the stock firmware assumes).
// AP22816BKEWT-7 = enable active LOW -> set to false (see GitHub issues #31, #48).
// Symptom of a wrong setting: no LEDs and/or the sensor error blink at boot.
constexpr bool POWER_SWITCH_ACTIVE_HIGH = true;

// ---------------------------------------------------------------------------
// Calibration
// ---------------------------------------------------------------------------
// Samples for calibration offset (one every 10 ms).
constexpr int ZERO_SAMPLES = 200;
// If any raw channel varies more than this (mT, max - min) during calibration,
// the knob was probably touched: calibration restarts.
constexpr float CALIB_MAX_SPREAD_MT = 1.5f;
// After this many restarts the calibration is accepted anyway.
constexpr int CALIB_MAX_RETRIES = 5;

// Slow baseline tracking while the knob is at rest (compensates thermal drift
// and spring creep). 0 disables it.
constexpr float BASELINE_RELAX_TAU_S = 30.0f;

// ---------------------------------------------------------------------------
// Motion processing
// ---------------------------------------------------------------------------
// Gains and sign fixes (order: Tx, Ty, Tz, Rx, Ry, Rz)
constexpr float GAIN_T[3] = {28.0f, 28.0f, 24.0f};
constexpr float GAIN_R[3] = {18.0f, 18.0f, 20.0f};
constexpr int SIGN_AXIS[6] = {-1, +1, -1, +1, +1, +1};

// Optional 6x6 decoupling matrix applied to (Tx, Ty, Tz, Rx, Ry, Rz) after
// gains/signs: out[i] = sum_j DECOUPLE[i][j] * in[j].
// Identity = no effect. Use it after assembly to cancel cross-talk, e.g. if
// tilting (Ry) leaks into Tx, set DECOUPLE[0][4] to a small negative value.
constexpr float DECOUPLE[6][6] = {
    {1, 0, 0, 0, 0, 0},
    {0, 1, 0, 0, 0, 0},
    {0, 0, 1, 0, 0, 0},
    {0, 0, 0, 1, 0, 0},
    {0, 0, 0, 0, 1, 0},
    {0, 0, 0, 0, 0, 1},
};

// Dead zones (in output units, same scale as AXIS_LIMIT)
constexpr float DEAD_T = 16.0f;
constexpr float DEAD_R = 20.0f;
// Hysteresis: an axis engages above DEAD * ratio and releases below DEAD.
constexpr float DEAD_HYSTERESIS_RATIO = 1.25f;

// true = original filter (fixed low-pass + hard dead zone), for comparison.
constexpr bool MOTION_LEGACY_FILTER = false;

// Legacy smoothing (only used when MOTION_LEGACY_FILTER is true)
constexpr float SMOOTH_TAU_S = 0.08f;

// One Euro filter (https://gery.casiez.net/1euro/)
//   MINCUTOFF: cutoff at rest (Hz). Lower = smoother but more lag.
//   BETA: how fast the cutoff rises with speed. Higher = less lag on quick moves.
constexpr float ONEEURO_MINCUTOFF_T = 2.0f;
constexpr float ONEEURO_MINCUTOFF_R = 2.0f;
constexpr float ONEEURO_BETA_T = 0.005f;
constexpr float ONEEURO_BETA_R = 0.005f;
constexpr float ONEEURO_DCUTOFF = 1.0f;

// Final axis output range. Must not exceed HID_LOGICAL_LIMIT, which is
// hard-coded in the HID report descriptor (HIDController.cpp).
constexpr float AXIS_LIMIT = 350.0f;
constexpr int HID_LOGICAL_LIMIT = 350;
static_assert(AXIS_LIMIT <= HID_LOGICAL_LIMIT,
              "AXIS_LIMIT exceeds the HID descriptor logical range");

// While an axis is non-zero, re-send the HID report at least this often even
// if unchanged (otherwise motion can stall when an axis is held at max).
constexpr unsigned long HID_RESEND_MS = 50;

// ---------------------------------------------------------------------------
// RGB LEDs
// ---------------------------------------------------------------------------
constexpr int LED_COUNT = 8;
constexpr int LED_BRIGHTNESS = 40;
constexpr unsigned long LED_IDLE_COLOR = 0x00FF00;
constexpr unsigned long LED_CALIBRATING_COLOR = 0x0000FF;
constexpr unsigned long LED_ERROR_COLOR = 0xFF0000;

// ---------------------------------------------------------------------------
// FSM timing
// ---------------------------------------------------------------------------
constexpr unsigned long IDLE_SLEEP_TIMEOUT_MS = 2UL * 60UL * 1000UL;
// While asleep, sensors are polled at this interval to wake on knob motion.
constexpr unsigned long SLEEP_POLL_MS = 50;
// Wake from sleep when any raw channel deviates this much from baseline (mT).
constexpr float SLEEP_WAKE_THRESHOLD_MT = 1.0f;
// Consecutive failed sensor reads before entering the error state.
constexpr int SENSOR_MAX_CONSECUTIVE_FAILURES = 100;

}  // namespace Config
