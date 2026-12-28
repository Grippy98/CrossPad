#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "nintendo_input.h"

// Switch 2 common BLE input protocol. See third_party/Switch2/README.md.
// Addresses here and in the manufacturer data are in NimBLE's on-air byte order.
namespace nintendo {
struct Candidate {
  uint16_t pid;
  bool sync;
};

inline bool advertisement(const uint8_t *ad, size_t len, const uint8_t host[6], Candidate &out) {
  while (len) {
    const size_t field = *ad++;
    if (!field || field > --len) return false;
    if (*ad == 0xff && field >= 19) {
      const uint8_t *m = ad + 1;
      if (m[0] == 0x53 && m[1] == 5 && m[5] == 0x7e && m[6] == 5) {
        const uint16_t pid = m[7] | (m[8] << 8);
        if (pid != Left && pid != Right && pid != Pro) return false;
        const uint8_t zero[6] = {};
        const bool sync = memcmp(m+12, zero, 6) == 0;
        if (!sync && memcmp(m+12, host, 6)) return false;
        out = {pid, sync};
        return true;
      }
    }
    ad += field;
    len -= field;
  }
  return false;
}

// GATT omits the report ID. Keep native Joy-Con 2 reports separate from
// common report 0x05 even though the three payloads are the same size.
enum class Role : uint8_t { Other, Input, LeftInput, RightInput, Command, Response, Enable, LeftOutput, RightOutput };
inline Role role(const uint8_t *uuid) {
  const uint8_t enable[] = {0x82,0xd2,0x6b,0xf9,0x56,0x19,0x51,0x8f,0x30,0x4e,0x64,0x19,0x5d,0xaf,0xc5,0x00};
  const uint8_t leftOut[] = {0x41,0x82,0xf1,0x14,0x0c,0x24,0xf4,0xa8,0x5d,0x48,0x71,0xa4,0xcb,0x26,0x93,0x28};
  const uint8_t rightOut[] = {0x49,0xc1,0x00,0x9e,0xb0,0xbb,0xa1,0x84,0xa7,0x46,0x1f,0xcd,0xfb,0xb0,0x19,0xfa};
  if (!memcmp(uuid, enable, 16)) return Role::Enable;
  if (!memcmp(uuid, leftOut, 16)) return Role::LeftOutput;
  if (!memcmp(uuid, rightOut, 16)) return Role::RightOutput;
  const uint8_t input[] = {0xd2,0x7f,0xdf,0x09,0x8f,0x11,0x8f,0x82,0xad,0x49,0xfe,0x89,0xbe,0xe9,0x7d,0xab};
  const uint8_t left[] = {0x2a,0xa3,0x41,0xb2,0x1c,0xa8,0x16,0xa7,0x32,0x4d,0x54,0x73,0xb5,0xbb,0x1b,0xcc};
  const uint8_t right[] = {0x42,0xf4,0x2b,0x14,0x67,0x8b,0x0c,0xb2,0xca,0x4c,0xfc,0x2f,0x1e,0xe0,0xa9,0xd5};
  const uint8_t command[] = {0x05,0xf0,0xe5,0x4f,0xa5,0x1e,0x44,0xaf,0x6c,0x4e,0xb7,0x8e,0xc9,0x4a,0x9d,0x64};
  const uint8_t response[] = {0x6a,0x83,0x11,0xb1,0x15,0x53,0x0a,0xa2,0x36,0x4d,0xd8,0xd9,0x61,0xa9,0x65,0xc7};
  if (!memcmp(uuid, input, 16)) return Role::Input;
  if (!memcmp(uuid, left, 16)) return Role::LeftInput;
  if (!memcmp(uuid, right, 16)) return Role::RightInput;
  if (!memcmp(uuid, command, 16)) return Role::Command;
  if (!memcmp(uuid, response, 16)) return Role::Response;
  return Role::Other;
}

struct Command {
  uint8_t group, sub, size;
  uint8_t data[20];
  size_t encode(uint8_t (&buf)[28]) const {
    if (size > sizeof(data)) return 0;
    const uint8_t header[8] = {group, 0x91, 1, sub, 0, size, 0, 0};
    memcpy(buf, header, 8);
    memcpy(buf+8, data, size);
    return 8+size;
  }
  bool matches(const uint8_t *buf, size_t n) const {
    return n >= 8 && buf[0] == group && buf[3] == sub;
  }
};

// Configure the controls, request the common input stream, then read user
// stick calibration, with a separate factory fallback for each stick.
static const Command setup[] = {
  {3, 13, 8, {1,0,255,255,255,255,255,255}}, {7,1,0,{}}, {0x16,1,0,{}},
  {0x0c,2,4,{0x27}}, {0x11,3,0,{}},
  {0x0a,8,20,{1,255,255,255,255,255,255,255,255,0x35,0,0x46}},
  {0x11,1,0,{}}, {0x0c,4,4,{0x27}}, {3,10,4,{5}},
  {0x10,1,0,{}}, {1,12,0,{}}, {1,1,4,{}}
};
// Joy-Con 2 BLE starts side notifications with selector 9. The selector
// isn't a literal report ID. Keep the Pro's existing sequence independent.
// https://github.com/novakpetya/linux-switch2/blob/main/PROTOCOL.md#9-selectstart-ble-input-mode
static const Command joyConSetup[] = {
  setup[0], setup[1], setup[2], {0x15,3,1,{0}},
  {0x0c,2,4,{0x94}}, setup[4], setup[5], {0x0c,4,4,{0x94}},
  {3,10,4,{9}}, setup[9], setup[10], setup[11]
};
static_assert(sizeof(joyConSetup) == sizeof(setup), "Calibration must start after either setup sequence");
inline const Command &setupStep(uint16_t pid, uint8_t index) {
  return (pid == Pro ? setup : joyConSetup)[index];
}
constexpr uint8_t firstCal = sizeof(setup)/sizeof(setup[0]);
constexpr uint8_t firstPair = firstCal + 4;
constexpr uint8_t led = firstPair + 4;
inline Command calibrationRead(uint8_t index) {
  const uint32_t addr = (index & 1 ? 0x130a8u : 0x1fc042u) + (index >= 2 ? 64 : 0);
  return {2,4,8,{11,0x7e,0,0,uint8_t(addr),uint8_t(addr>>8),uint8_t(addr>>16),0}};
}
inline bool applyCalibration(Calibration &cal, uint16_t pid, uint8_t index,
                             const uint8_t *report, size_t n) {
  if (n < 27 || report[8] != 11 || memcmp(report+12, calibrationRead(index).data+4, 4)) return false;
  return index < 2 ? calibrate(cal, pid, report+16, 11) : calibrateRight(cal, report+16, 11);
}

// Scan only for a missing saved controller or during explicit enrollment.
// The passive scan window is measured in 0.625 ms units per 100 ms interval.
inline uint16_t scanWindow(bool pairing, bool playing, int active, int saved, bool configuring) {
  if (configuring || active >= 3 || (!pairing && active >= saved)) return 0;
  if (playing) return pairing ? 32 : 12;
  return pairing ? 80 : 40;
}
}  // namespace nintendo
