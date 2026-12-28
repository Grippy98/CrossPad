// Run tools/test_nintendo_protocol.sh with a desktop C++11 compiler.
#include "nintendo_protocol.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstring>

namespace ns = nintendo;

static void advertisements() {
  const uint8_t host[] = {1, 2, 3, 4, 5, 6};
  uint8_t ad[] = {
    2, 1, 6,       // flags
    3, 0xff, 0, 0, // unrelated short manufacturer field
    19, 0xff, 0x53, 5, 0, 0, 0, 0x7e, 5, 0x69, 0x20, 0, 0, 0,
    0, 0, 0, 0, 0, 0
  };
  ns::Candidate candidate{};
  const uint16_t pids[] = {0x2066, 0x2067, 0x2069};
  for (const auto pid : pids) {
    ad[16] = uint8_t(pid);
    memset(ad+21, 0, 6);
    assert(ns::advertisement(ad, sizeof ad, host, candidate));
    assert(candidate.pid == pid && candidate.sync);
    memcpy(ad+21, host, 6);
    assert(ns::advertisement(ad, sizeof ad, host, candidate));
    assert(candidate.pid == pid && !candidate.sync);
    std::reverse(ad+21, ad+27);
    assert(!ns::advertisement(ad, sizeof ad, host, candidate));
  }

  memcpy(ad+21, host, 6);
  for (size_t len = 0; len < sizeof ad; ++len)
    assert(!ns::advertisement(ad, len, host, candidate));
  // Reject invalid lengths, type, manufacturer, VID, PID or target address.
  struct Edit { int offset; uint8_t value; };
  const Edit invalid[] = {{0,0}, {0,255}, {7,18}, {7,20}, {8,1}, {9,0}, {10,0},
                          {14,0}, {15,0}, {16,0x68}, {17,0}, {21,0}, {26,0}};
  candidate = {0xabcd, true};
  for (const auto &bad : invalid) {
    const uint8_t original = ad[bad.offset];
    ad[bad.offset] = bad.value;
    assert(!ns::advertisement(ad, sizeof ad, host, candidate));
    assert(candidate.pid == 0xabcd && candidate.sync);
    ad[bad.offset] = original;
  }
}

static void characteristics() {
  // UUIDs in canonical order. NimBLE stores them least-significant byte first.
  struct Entry { ns::Role role; uint8_t uuid[16]; };
  const Entry entries[] = {
    {ns::Role::LeftInput, {0xcc,0x1b,0xbb,0xb5,0x73,0x54,0x4d,0x32,0xa7,0x16,0xa8,0x1c,0xb2,0x41,0xa3,0x2a}},
    {ns::Role::RightInput,{0xd5,0xa9,0xe0,0x1e,0x2f,0xfc,0x4c,0xca,0xb2,0x0c,0x8b,0x67,0x14,0x2b,0xf4,0x42}},
    {ns::Role::Input,    {0xab,0x7d,0xe9,0xbe,0x89,0xfe,0x49,0xad,0x82,0x8f,0x11,0x8f,0x09,0xdf,0x7f,0xd2}},
    {ns::Role::Command,  {0x64,0x9d,0x4a,0xc9,0x8e,0xb7,0x4e,0x6c,0xaf,0x44,0x1e,0xa5,0x4f,0xe5,0xf0,0x05}},
    {ns::Role::Response, {0xc7,0x65,0xa9,0x61,0xd9,0xd8,0x4d,0x36,0xa2,0x0a,0x53,0x15,0xb1,0x11,0x83,0x6a}}
  };
  for (const auto &e : entries) {
    uint8_t le[16];
    std::reverse_copy(e.uuid, e.uuid+16, le);
    assert(ns::role(le) == e.role && ns::role(e.uuid) == ns::Role::Other);
    le[15] ^= 1;
    assert(ns::role(le) == ns::Role::Other);
  }
}

static void commands() {
  uint8_t buf[28];
  const uint8_t request[] = {3,0x91,1,10,0,4,0,0,5,0,0,0};
  const ns::Command &stream = ns::setup[8];
  memset(buf, 0xaa, sizeof buf);
  assert(stream.encode(buf) == sizeof request && !memcmp(buf, request, sizeof request));
  assert(buf[12] == 0xaa);
  uint8_t reply[] = {3,1,0,10,0,0,0,0};
  for (size_t n = 0; n < sizeof reply; ++n) assert(!stream.matches(reply, n));
  assert(stream.matches(reply, sizeof reply));
  reply[0]++;
  assert(!stream.matches(reply, sizeof reply));
  reply[0]--;
  reply[3]++;
  assert(!stream.matches(reply, sizeof reply));

  assert(ns::firstCal == 12 && ns::firstPair == 16 && ns::led == 20);
  for (auto pid : {ns::Left, ns::Right}) {
    const uint8_t start[] = {3,0x91,1,10,0,4,0,0,9,0,0,0};
    assert(ns::setupStep(pid, 8).encode(buf) == sizeof start && !memcmp(buf, start, sizeof start));
    assert(ns::setupStep(pid, 3).group == 0x15 && ns::setupStep(pid, 3).sub == 3);
    assert(ns::setupStep(pid, 4).data[0] == 0x94 && ns::setupStep(pid, 7).data[0] == 0x94);
  }
  assert(ns::setupStep(ns::Pro, 8).data[0] == 5);
  for (const auto &step : ns::setup) {
    size_t n = step.encode(buf);
    assert(n >= 8 && n <= sizeof buf && n == size_t(buf[5]) + 8);
  }
  assert(ns::setup[1].encode(buf) == 8 && buf[5] == 0);
  ns::Command full = ns::setup[5];
  full.data[19] = 0xfe;
  assert(full.encode(buf) == sizeof buf && buf[27] == 0xfe);
  full.size = 21;
  memset(buf, 0xaa, sizeof buf);
  assert(full.encode(buf) == 0);
  for (auto byte : buf) assert(byte == 0xaa);
}

static void calibration() {
  const uint8_t addresses[][4] = {
    {0x42,0xc0,0x1f,0}, {0xa8,0x30,1,0}, {0x82,0xc0,0x1f,0}, {0xe8,0x30,1,0}
  };
  for (uint8_t i = 0; i < 4; ++i) {
    const auto cmd = ns::calibrationRead(i);
    uint8_t buf[28];
    const uint8_t prefix[] = {2,0x91,1,4,0,8,0,0,11,0x7e,0,0};
    assert(cmd.encode(buf) == 16 && !memcmp(buf, prefix, sizeof prefix));
    assert(!memcmp(buf+12, addresses[i], 4));
    uint8_t report[] = {
      2,1,0,4,0,19,0,0,11,0x7e,0,0,0,0,0,0,
      0xd0,0x47,0x83, 0,6,0x60, 0,6,0x60, 0,0 // center 2000,2100 and spans 1536
    };
    ns::Calibration cal;
    memcpy(report+12, addresses[i], 4);
    for (size_t n = 0; n < sizeof report; ++n)
      assert(!ns::applyCalibration(cal, ns::Pro, i, report, n));
    assert(!ns::applyCalibration(cal, ns::Pro, i^1, report, sizeof report));
    report[8] = 10;
    assert(!ns::applyCalibration(cal, ns::Pro, i, report, sizeof report));
    assert(cal.primary.center.x == 2048 && cal.secondary.center.x == 2048);
    report[8] = 11;
    assert(ns::applyCalibration(cal, ns::Pro, i, report, sizeof report));
    const auto &stick = i < 2 ? cal.primary : cal.secondary;
    const auto &other = i < 2 ? cal.secondary : cal.primary;
    assert(stick.center.x == 2000 && stick.center.y == 2100 && other.center.x == 2048);
    memset(report+16, 0xff, 11);
    assert(!ns::applyCalibration(cal, ns::Pro, i, report, sizeof report));
    assert(stick.center.x == 2000);
  }
}

static void scanWindows() {
  assert(ns::scanWindow(false, false, 0, 0, false) == 0);
  assert(ns::scanWindow(false, false, 0, 1, false) == 40);
  assert(ns::scanWindow(false, true, 1, 2, false) == 12);
  assert(ns::scanWindow(false, true, 2, 2, false) == 0);
  assert(ns::scanWindow(true, false, 0, 0, false) == 80);
  assert(ns::scanWindow(true, true, 2, 1, false) == 32);
  for (bool pairing : {false, true}) {
    assert(ns::scanWindow(pairing, false, 3, 5, false) == 0);
    assert(ns::scanWindow(pairing, false, 0, 1, true) == 0);
  }
}

int main() {
  advertisements();
  characteristics();
  commands();
  calibration();
  scanWindows();
  puts("Switch 2 BLE discovery, commands, calibration replies and scan policy passed.");
}
