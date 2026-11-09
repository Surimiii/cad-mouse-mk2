#include "controllers/HIDController.h"

#include <math.h>

#include "Config.h"

namespace {
const uint8_t kHidReportDescriptor[] PROGMEM = {
    0x05, 0x01,        // USAGE_PAGE (Generic Desktop)
    0x09, 0x08,        // USAGE (Multi-axis Controller)
    0xA1, 0x01,        // COLLECTION (Application)
    0xA1, 0x00,        // COLLECTION (Physical)
    0x85, 0x01,        // REPORT_ID (1)
    0x16, 0xA2, 0xFE,  // LOGICAL_MINIMUM  (-350)
    0x26, 0x5E, 0x01,  // LOGICAL_MAXIMUM  (350)
    0x09, 0x30,        // USAGE (X)     
    0x09, 0x31,        // USAGE (Y)
    0x09, 0x32,        // USAGE (Z)
    0x09, 0x33,        // USAGE (Rx)
    0x09, 0x34,        // USAGE (Ry)
    0x09, 0x35,        // USAGE (Rz)
    0x75, 0x10,        // REPORT_SIZE (16)
    0x95, 0x06,        // REPORT_COUNT (6)
    0x81, 0x02,        // INPUT (Data,Var,Abs)
    0xC0,              // END_COLLECTION
    0xA1, 0x00,        // COLLECTION (Physical)
    0x85, 0x03,        // REPORT_ID (3)
    0x05, 0x09,        // USAGE_PAGE (Button)
    0x19, 0x01,        // USAGE_MINIMUM (Button 1)
    0x29, 0x02,        // USAGE_MAXIMUM (Button 2)
    0x15, 0x00,        // LOGICAL_MINIMUM (0)
    0x25, 0x01,        // LOGICAL_MAXIMUM (1)
    0x75, 0x01,        // REPORT_SIZE (1)
    0x95, 0x02,        // REPORT_COUNT (2)
    0x81, 0x02,        // INPUT (Data,Var,Abs)
    0x95, 0x0E,        // REPORT_COUNT (14) padding
    0x81, 0x01,        // INPUT (Const,Array,Abs)
    0xC0,              // END_COLLECTION
    0xC0               // END_COLLECTION
};
}

void HIDController::begin() {
  if (!TinyUSBDevice.isInitialized()) {
    TinyUSBDevice.begin(0);
  }
  usbHid_.setReportDescriptor(kHidReportDescriptor, sizeof(kHidReportDescriptor));
  usbHid_.setPollInterval(1);
  usbHid_.begin();
}

void HIDController::task() { TinyUSBDevice.task(); }

HIDController::ReportAxes HIDController::makeAxesReport(const float motion[6]) {
  auto toAxis = [](float v) -> int16_t {
    const long r = lroundf(v);
    if (r > Config::HID_LOGICAL_LIMIT) return Config::HID_LOGICAL_LIMIT;
    if (r < -Config::HID_LOGICAL_LIMIT) return -Config::HID_LOGICAL_LIMIT;
    return static_cast<int16_t>(r);
  };
  ReportAxes axes{};
  axes.x = toAxis(motion[0]);
  axes.y = toAxis(motion[1]);
  axes.z = toAxis(motion[2]);
  axes.rx = toAxis(motion[3]);
  axes.ry = toAxis(motion[4]);
  axes.rz = toAxis(motion[5]);
  return axes;
}

bool HIDController::axesReportChanged(const ReportAxes& axes) const {
  return axes.x != lastSentAxes_.x ||
         axes.y != lastSentAxes_.y ||
         axes.z != lastSentAxes_.z ||
         axes.rx != lastSentAxes_.rx ||
         axes.ry != lastSentAxes_.ry ||
         axes.rz != lastSentAxes_.rz;
}

bool HIDController::axesNonZero(const ReportAxes& axes) {
  return axes.x != 0 || axes.y != 0 || axes.z != 0 ||
         axes.rx != 0 || axes.ry != 0 || axes.rz != 0;
}

bool HIDController::sendReports(const float motion[6], uint16_t buttonBits) {
  const ReportAxes axes = makeAxesReport(motion);
  const uint16_t bits = buttonBits & 0x0003;
  const unsigned long now = millis();
  bool sent = false;

  // Re-send unchanged non-zero axes periodically: some hosts/drivers stop
  // moving when a held (e.g. saturated) value is not repeated.
  const bool sendAxes =
      axesReportChanged(axes) ||
      (axesNonZero(axes) && (now - lastAxesSentMs_) >= Config::HID_RESEND_MS);

  // Only commit the "sent" state when the transfer was actually queued.
  // The endpoint is usually busy right after one report, so the other one
  // simply goes out on a later loop iteration instead of being lost.
  if (sendAxes && usbHid_.ready()) {
    if (usbHid_.sendReport(0x01, &axes, sizeof(axes))) {
      lastSentAxes_ = axes;
      lastAxesSentMs_ = now;
      sent = true;
    }
  }

  if (bits != buttonBitsSent_ && usbHid_.ready()) {
    ReportButtons btn{};
    btn.bits = bits;
    if (usbHid_.sendReport(0x03, &btn, sizeof(btn))) {
      buttonBitsSent_ = bits;
      sent = true;
    }
  }

  return sent;
}

void HIDController::sendNeutral() {
  static const float kZero[6] = {};
  sendReports(kZero, 0);
}
