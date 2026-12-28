#pragma once

// Switch 2 common (GATT 0x000a) and Joy-Con 2 side (0x000e) input reports.
// Field references:
// https://github.com/ndeadly/switch2_controller_research/blob/master/hid_reports.md
// https://github.com/novakpetya/linux-switch2/blob/main/PROTOCOL.md (sections 11, 13–17, 30, 35)
// https://github.com/libsdl-org/SDL/blob/main/src/joystick/hidapi/SDL_hidapi_switch2.c
#include <stddef.h>
#include <stdint.h>
#include "gip.h"

namespace nintendo {

constexpr uint16_t Pro = 0x2069, Left = 0x2067, Right = 0x2066;
constexpr size_t CommonReportBytes = 63;
constexpr size_t SideReportBytes = 63;

struct Stick {
  struct XY { int x, y; };
  XY center{2048, 2048};
  XY positive{1600, 1600};
  XY negative{1600, 1600};
};

struct Calibration {
  Stick primary;    // Pro left, or the sole stick on either Joy-Con
  Stick secondary;  // Pro right
};

namespace detail {

inline Stick::XY unpackXY(const uint8_t *p) {
  return {p[0] + ((p[1] & 15) << 8), (p[1] >> 4) + (p[2] << 4)};
}

inline bool validAxis(int center, int pos, int neg) {
  // Reject erased, partial and zero-span records before changing either axis.
  return neg > 0 && pos > 0 && center >= neg && center + pos <= 4095;
}

inline bool loadStick(Stick &stick, const uint8_t *data, size_t length) {
  if (!data || length < 9) return false;
  const auto origin = unpackXY(data);
  const auto up = unpackXY(data + 3);
  const auto down = unpackXY(data + 6);
  if (!validAxis(origin.x, up.x, down.x) || !validAxis(origin.y, up.y, down.y)) return false;
  stick.center = origin;
  stick.positive = up;
  stick.negative = down;
  return true;
}

// Compute a symmetric intermediate range. Applying rotation before clipping
// avoids wrapping -32768 onto itself when flipping an axis.
inline int scale(int v, int center, int pos, int neg) {
  int d = v - center;
  if (d >= pos) return 32768;
  if (d <= -neg) return -32768;
  return d * 32768 / (d < 0 ? neg : pos);
}

inline Stick::XY readStick(const Stick &s, const uint8_t *data) {
  const auto raw = unpackXY(data);
  if (raw.x == 0 && raw.y == 0) return {0, 0};  // no stick sample yet
  return {scale(raw.x, s.center.x, s.positive.x, s.negative.x),
          scale(raw.y, s.center.y, s.positive.y, s.negative.y)};
}

inline int16_t axis(int v) { return int16_t(v > 32767 ? 32767 : v); }

// Report 5's voltage field can read well below cell voltage. Use rough
// display bands observed against the console gauge on a T-Dongle-S3.
// https://github.com/MukiEX/joycon2-dongle#boards
// The lowest level is a red warning. Unavailable readings show a dash.
inline int8_t batteryBand(int raw) {
  if (raw < 2200 || raw > 4500) return -1;
  return raw < 3100 ? 0 : raw < 3170 ? 1 : raw < 3240 ? 2 : 3;
}

inline uint16_t face(uint8_t bits, uint16_t pid) {
  // Columns follow the source nibble in least-significant-bit order.
  // Leave labels behind and preserve physical positions after rotation.
  static constexpr uint16_t map[][4] = {
    {GIP_BTN_X, GIP_BTN_Y, GIP_BTN_A, GIP_BTN_B}, // Pro: Y, X, B, A
    {GIP_BTN_B, GIP_BTN_X, GIP_BTN_Y, GIP_BTN_A}, // Left CCW: down, up, right, left
    {GIP_BTN_Y, GIP_BTN_B, GIP_BTN_X, GIP_BTN_A}  // Right CW: Y, X, B, A
  };
  const auto &row = map[pid == Pro ? 0 : pid == Left ? 1 : 2];
  uint16_t buttons = 0;
  for (int i = 0; i < 4; ++i)
    if (bits & (1u << i)) buttons |= row[i];
  return buttons;
}

}  // namespace detail

// At 0x1fc042 the two-byte user marker has already been skipped. Each block
// uses the same nine-byte layout as factory calibration at 0x130a8.
inline bool calibrate(Calibration &cal, uint16_t pid, const uint8_t *data, size_t length) {
  if (pid != Left && pid != Right && pid != Pro) return false;
  bool loaded = detail::loadStick(cal.primary, data, length);
  if (data && pid == Pro && length >= 0x40 + 9)
    loaded = detail::loadStick(cal.secondary, data + 0x40, length - 0x40) || loaded;
  return loaded;
}

// Pro Controller 2 second stick, separate SPI read at 0x1fc082 or 0x130e8.
inline bool calibrateRight(Calibration &cal, const uint8_t *data, size_t length) {
  return detail::loadStick(cal.secondary, data, length);
}

// GATT omits the report ID. Feed only notifications from the common input
// characteristic, never the controller-specific 0x000e characteristic.
inline bool decode(PadInput &out, int8_t &battery, uint16_t pid, const Calibration &cal,
                   const uint8_t *data, size_t length) {
  if (!data || length != CommonReportBytes || (pid != Pro && pid != Left && pid != Right))
    return false;

  PadInput p{};
  const uint8_t right = data[4], system = data[5], left = data[6];
  p.buttons = detail::face(pid == Left ? left : right, pid);
  if (pid != Right) {
    if (system & 0x01) p.buttons |= GIP_BTN_VIEW;
    p.share = (system & 0x20) != 0;
  }
  if (pid != Left) {
    if (system & 0x02) p.buttons |= GIP_BTN_MENU;
    p.guide = (system & 0x10) != 0;
  }

  // Raw Y increases upwards. PadInput uses the HID convention (up negative).
  const auto a = detail::readStick(cal.primary, data + (pid == Right ? 13 : 10));
  if (pid == Pro) {
    const auto b = detail::readStick(cal.secondary, data + 13);
    p.lx = detail::axis(a.x);
    p.ly = detail::axis(-a.y);
    p.rx = detail::axis(b.x);
    p.ry = detail::axis(-b.y);
    if (left & 1) p.buttons |= GIP_BTN_DDOWN;
    if (left & 2) p.buttons |= GIP_BTN_DUP;
    if (left & 4) p.buttons |= GIP_BTN_DRIGHT;
    if (left & 8) p.buttons |= GIP_BTN_DLEFT;
    if (system & 8) p.buttons |= GIP_BTN_L3;
    if (system & 4) p.buttons |= GIP_BTN_R3;
    if (left & 0x40) p.buttons |= GIP_BTN_LB;
    if (right & 0x40) p.buttons |= GIP_BTN_RB;
    p.lt = left & 0x80 ? 1023 : 0;
    p.rt = right & 0x80 ? 1023 : 0;
  } else {
    const bool ccw = pid == Left;
    const uint8_t buttons = ccw ? left : right;
    p.lx = detail::axis(ccw ? -a.y : a.y);
    p.ly = detail::axis(ccw ? -a.x : a.x);
    if (buttons & 0x20) p.buttons |= GIP_BTN_LB;  // SL
    if (buttons & 0x10) p.buttons |= GIP_BTN_RB;  // SR
    if (system & (ccw ? 8 : 4)) p.buttons |= GIP_BTN_L3;
    p.lt = buttons & 0x40 ? 1023 : 0;
    p.rt = buttons & 0x80 ? 1023 : 0;
  }

  out = p;
  battery = detail::batteryBand(data[31] + (data[32] << 8));
  return true;
}

// Native Joy-Con 2 notifications on 0x000e omit their 0x07 (L) or 0x08 (R)
// report ID. Both halves put the active stick at byte 5.
inline bool decodeSide(PadInput &out, int8_t &battery, uint16_t pid, const Calibration &cal,
                       const uint8_t *data, size_t length) {
  if (!data || length != SideReportBytes || (pid != Left && pid != Right)) return false;

  const bool left = pid == Left;
  const uint8_t primary = data[2], secondary = data[3];
  static constexpr uint16_t faces[][4] = {
    {GIP_BTN_B, GIP_BTN_Y, GIP_BTN_A, GIP_BTN_X}, // Left CCW: down, right, left, up
    {GIP_BTN_X, GIP_BTN_A, GIP_BTN_Y, GIP_BTN_B}  // Right CW: B, A, Y, X
  };
  PadInput p{};
  for (int bit = 0; bit < 4; ++bit)
    if (primary & (1u << bit)) p.buttons |= faces[left ? 0 : 1][bit];
  p.lt = primary & 0x10 ? 1023 : 0;  // L or R
  p.rt = primary & 0x20 ? 1023 : 0;  // ZL or ZR
  if (primary & 0x40) p.buttons |= left ? GIP_BTN_VIEW : GIP_BTN_MENU;
  if (primary & 0x80) p.buttons |= GIP_BTN_L3;
  if (secondary & 0x80) p.buttons |= GIP_BTN_LB;  // SL
  if (secondary & 0x40) p.buttons |= GIP_BTN_RB;  // SR
  p.share = left && (secondary & 1);
  p.guide = !left && (secondary & 1);

  const auto a = detail::readStick(cal.primary, data + 5);
  p.lx = detail::axis(left ? -a.y : a.y);
  p.ly = detail::axis(left ? -a.x : a.x);
  const int level = (data[1] >> 2) & 15; // native 0–9, ignoring charge/power flags
  battery = level > 9 ? -1 : level < 2 ? 0 : level < 5 ? 1 : level < 7 ? 2 : 3;
  out = p;
  return true;
}

}  // namespace nintendo
