#pragma once
#include <stddef.h>
#include <stdint.h>

namespace usb_rumble {
struct Command {
  int slot;
  uint8_t left, right, lt, rt;
};

// Round each unsigned USB level to the nearest whole GIP percentage.
constexpr uint8_t percent(uint8_t level) {
  return (level * 100u + 127u) / 255u;
}

// Arduino USBHID passes the one-based report ID separately on both paths.
inline bool hid(Command &cmd, int slots, uint8_t id, const uint8_t *data, size_t len) {
  if (!data || len != 4 || id == 0 || id > slots) return false;
  cmd = {id - 1, percent(data[0]), percent(data[1]), percent(data[2]), percent(data[3])};
  return true;
}

// Wired Xbox 360 output: 00 08 00 strong weak 00 00 00. Some hosts pad
// transfers to the endpoint size. There are no trigger motors in this format.
inline bool xinput(Command &cmd, int slot, int slots, const uint8_t *data, size_t len) {
  if (!data || len < 8 || len > 32 || slot < 0 || slot >= slots ||
      data[0] != 0 || data[1] != 8 || data[2] != 0) return false;
  cmd = {slot, percent(data[3]), percent(data[4]), 0, 0};
  return true;
}
}  // namespace usb_rumble
