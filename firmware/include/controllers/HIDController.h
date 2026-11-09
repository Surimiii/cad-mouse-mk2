#pragma once

#include <Adafruit_TinyUSB.h>
#include <Arduino.h>

class HIDController {
 public:
  void begin();
  void task();
  // Sends axis/button reports when they changed (axes are also re-sent every
  // Config::HID_RESEND_MS while non-zero). Returns true if a report was sent.
  bool sendReports(const float motion[6], uint16_t buttonBits);
  // Drives the host back to rest (all axes 0, no buttons). Call every loop
  // while not in Idle: it only transmits until the neutral state is delivered.
  void sendNeutral();

 private:
  struct __attribute__((packed)) ReportAxes {
    int16_t x, y, z, rx, ry, rz;
  };

  struct __attribute__((packed)) ReportButtons {
    uint16_t bits;
  };

  static ReportAxes makeAxesReport(const float motion[6]);
  bool axesReportChanged(const ReportAxes& axes) const;

  Adafruit_USBD_HID usbHid_;
  static bool axesNonZero(const ReportAxes& axes);

  uint16_t buttonBitsSent_ = 0;
  ReportAxes lastSentAxes_{};
  unsigned long lastAxesSentMs_ = 0;
};
