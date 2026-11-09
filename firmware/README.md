You can customize several variables to tune gains, smoothing, and deadzones for all six axes.
Most of these settings are defined in [`Config.h`](include/Config.h) and are the main place to adjust the overall feel of the device.

```cpp
// Gains and sign fixes
constexpr float GAIN_T[3] = {28.0f, 28.0f, 24.0f};
constexpr float GAIN_R[3] = {18.0f, 18.0f, 20.0f};
constexpr int SIGN_AXIS[6] = {-1, +1, -1, +1, +1, +1};

// Dead zones (with hysteresis and a progressive onset)
constexpr float DEAD_T = 16.0f;
constexpr float DEAD_R = 20.0f;
constexpr float DEAD_HYSTERESIS_RATIO = 1.25f;

// One Euro smoothing (MOTION_LEGACY_FILTER = true restores the original filter)
constexpr float ONEEURO_MINCUTOFF_T = 2.0f;  // lower = smoother at rest
constexpr float ONEEURO_BETA_T = 0.005f;     // higher = less lag on fast moves
```

### Hardware option: load-switch polarity

The sensor board uses AP22816 load switches to power the sensors and LEDs. The
**A** variant (AP22816AKEWT-7) has an active-high enable, the **B** variant
(AP22816BKEWT-7) is active-low. The firmware defaults to active-high. If your
board uses the B variant (no LEDs, red error blink at boot), set:

```cpp
constexpr bool POWER_SWITCH_ACTIVE_HIGH = false;
```

### Status LEDs

| Ring | Meaning |
| --- | --- |
| Blue spinner | Calibrating, do not touch the knob (restarts automatically if the knob moves) |
| Solid green | Ready |
| Off | Sleep (wakes on a button press or knob motion) |
| Red blink | Sensor(s) not responding. The serial monitor (115200 baud) says which one |

Hold both buttons for 3 s to recalibrate.

### Driver support

`platformio.ini` sets the USB VID/PID of a SpaceMouse Compact so that 3DxWare
(Windows/macOS) and spacenavd (Linux) pick the device up. Comment out the
`usb_vid`, `usb_pid` and `usb_manufacturer` lines to enumerate as a generic HID
multi-axis controller instead. See the video at [6:23](https://youtu.be/62xlzGs8LXA?si=ld2shDCaTxOLIGB8&t=383).

### Tuning after assembly

1. Set `ENABLE_TELEMETRY = true` and open [Teleplot](https://github.com/nesnes/teleplot) (or any serial plotter) at 115200 baud.
2. At rest every axis should read 0. If an axis flickers, raise its dead zone or lower `ONEEURO_MINCUTOFF_*`.
3. Push and twist along one axis at a time. Fix the direction with `SIGN_AXIS` and the range with `GAIN_T` / `GAIN_R`.
4. If one movement also drives another axis (cross-talk, e.g. tilting also translates), compensate it with the `DECOUPLE` matrix: `DECOUPLE[i][j]` adds a fraction of axis `j` to axis `i`. Start with small values (±0.1 to 0.3).
5. Set `ENABLE_TELEMETRY` back to `false`.

### Tests

The filter and dead-zone maths (`include/MotionMath.h`) have host unit tests:
`pio test -e native` (needs a host C++ compiler such as MinGW g++).

### Motion processing

⚠️ As mentioned in the video, the motion processing still needs work and may eventually be replaced entirely. This is beyond me for now, so contributions and improvements are welcome.

There is bleed between the axis due to the way each of them is calculated independently. This implementation also assumes the readings from the sensors are linear, which is not true.

If you want to experiment with different motion processing approaches, you can modify the [`MotionController`](src/controllers/MotionController.cpp). The current implementation is as follows:

**Sensor layout:**
- `mag1` = bottom
- `mag2` = top left
- `mag3` = top right

```
Tx = (mag1x + mag2x + mag3x) / 3
Ty = (mag1y + mag2y + mag3y) / 3
Tz = (mag1z + mag2z + mag3z) / 3

Rx = sqrt(3) * (mag2z + mag3z - 2 * mag1z) / 3
Ry = mag3z - mag2z
Rz = sum_i (posXi * magYi - posYi * magXi)
```
- `Tx`, `Ty`, `Tz`: average of all three sensors
- `Ry`: left-right z difference across the top edge
- `Rx`: top pair versus bottom, scaled for the triangle geometry
- `Rz`: twist estimate from the x/y sensor positions
