// Run tools/test_nintendo_input.sh with a desktop C++11 compiler.
#include "nintendo_input.h"
#include <cassert>
#include <cstdio>
#include <cstring>

namespace ns = nintendo;
using Raw = uint8_t[63];

static void sample(uint8_t *p, int x, int y) {
  const unsigned packed = (unsigned(y) << 12) | unsigned(x);
  for (unsigned n = 0; n != 3; ++n) p[n] = uint8_t(packed >> (8*n));
}

static PadInput check(uint16_t pid, const Raw &report, const ns::Calibration &cal = ns::Calibration{}) {
  PadInput p{};
  int8_t battery;
  assert(ns::decode(p, battery, pid, cal, report, sizeof report));
  return p;
}

static void verifyFaces() {
  // Each test vector lists the four physical positions south, east, west,
  // north, plus the offset of the button byte used by this device.
  struct Case { uint16_t pid; int offset; uint8_t keys[4]; };
  const Case cases[] = {
    {ns::Pro,   4, {4,8,1,2}}, // B, A, Y, X
    {ns::Left,  6, {8,1,2,4}}, // left, down, up, right
    {ns::Right, 4, {8,2,4,1}}  // A, X, B, Y
  };
  const uint16_t xbox[] = {GIP_BTN_A, GIP_BTN_B, GIP_BTN_X, GIP_BTN_Y};
  for (const auto &c : cases) {
    for (int i = 0; i < 4; ++i) {
      Raw report{};
      report[c.offset] = c.keys[i];
      assert(check(c.pid, report).buttons == xbox[i]);
    }
  }
}

static void verifyPro() {
  Raw report{};
  report[4] = 0xc0;       // R + ZR
  report[5] = 0x3f;       // minus, plus, both sticks, Home, Capture
  report[6] = 0x46;       // L + up + right
  sample(report + 10, 448, 3648);
  sample(report + 13, 2848, 1248);
  auto p = check(ns::Pro, report);
  assert(p.lx == -32768 && p.ly == -32768 && p.rx == 16384 && p.ry == 16384);
  assert(p.lt == 0 && p.rt == 1023 && p.guide && p.share);
  assert(p.buttons == (GIP_BTN_LB | GIP_BTN_RB | GIP_BTN_L3 | GIP_BTN_R3 |
                       GIP_BTN_VIEW | GIP_BTN_MENU | GIP_BTN_DUP | GIP_BTN_DRIGHT));
  report[4] = 0;
  report[5] = 0;
  report[6] = 0x89;
  p = check(ns::Pro, report);
  assert(!p.guide && !p.share && p.lt == 1023 && !p.rt);
  assert(p.buttons == (GIP_BTN_DDOWN | GIP_BTN_DLEFT));
}

static void verifySideways() {
  Raw report{};
  report[6] = 0x60; // SL and L
  report[4] = 0x90; // SR and ZR
  report[5] = 0x3f;
  sample(report + 10, 3648, 2848); // right and up become up and left
  sample(report + 13, 448, 3648);  // left and up become up and right
  const auto l = check(ns::Left, report);
  const auto r = check(ns::Right, report);
  assert(l.lx == -16384 && l.ly == -32768 && !l.rx && !l.ry);
  assert(r.lx == 32767 && r.ly == -32768 && !r.rx && !r.ry);
  assert(l.buttons == (GIP_BTN_LB | GIP_BTN_VIEW | GIP_BTN_L3));
  assert(r.buttons == (GIP_BTN_RB | GIP_BTN_MENU | GIP_BTN_L3));
  assert(l.share && !l.guide && l.lt == 1023 && !l.rt);
  assert(!r.share && r.guide && !r.lt && r.rt == 1023);
  report[6] = 0x10;
  report[4] = 0x20;
  report[5] = 0;
  assert(check(ns::Left, report).buttons == GIP_BTN_RB);
  assert(check(ns::Right, report).buttons == GIP_BTN_LB);
}

static void verifyNativeSides() {
  ns::Calibration cal;
  PadInput p{};
  int8_t battery = 2;
  Raw report{};
  p.buttons = GIP_BTN_A;
  assert(!ns::decodeSide(p, battery, ns::Left, cal, nullptr, 63));
  assert(!ns::decodeSide(p, battery, ns::Left, cal, report, 62));
  assert(!ns::decodeSide(p, battery, ns::Right, cal, report, 64));
  assert(!ns::decodeSide(p, battery, ns::Pro, cal, report, 63));
  assert(!ns::decodeSide(p, battery, 0x9999, cal, report, 63));
  assert(p.buttons == GIP_BTN_A && battery == 2);

  // Physical south, east, west, north on each sideways controller.
  struct Side { uint16_t pid, menu; uint8_t keys[4]; };
  const Side sides[] = {
    {ns::Left,  GIP_BTN_VIEW, {4,1,8,2}}, // left, down, up, right
    {ns::Right, GIP_BTN_MENU, {2,8,1,4}}  // A, X, B, Y
  };
  const uint16_t xbox[] = {GIP_BTN_A, GIP_BTN_B, GIP_BTN_X, GIP_BTN_Y};
  for (const auto &s : sides) {
    const bool left = s.pid == ns::Left;
    memset(report, 0xff, sizeof report); // counter, status and motion are ignored
    report[3] = 0x3e; // reserved, GL/GR and C
    sample(report+5, 2048, 2048);
    for (int i = 0; i < 4; ++i) {
      report[2] = s.keys[i];
      assert(ns::decodeSide(p, battery, s.pid, cal, report, sizeof report));
      assert(p.buttons == xbox[i] && !p.guide && !p.share);
      assert(!p.lx && !p.ly && !p.rx && !p.ry && !p.lt && !p.rt);
    }
    report[2] = 0xd0;  // stick, minus/plus and L/R
    report[3] = 0x81;  // SL and Capture/Home
    sample(report+5, 3648, 2848);
    assert(ns::decodeSide(p, battery, s.pid, cal, report, sizeof report));
    assert(p.buttons == (GIP_BTN_L3 | GIP_BTN_LB | s.menu));
    assert(p.share == left && p.guide == !left && p.lt == 1023 && !p.rt);
    assert(p.lx == (left ? -16384 : 16384) && p.ly == (left ? -32768 : 32767));

    report[2] = 0x20; // ZL/ZR
    report[3] = 0x40; // SR
    ns::Calibration adjusted;
    adjusted.primary.center = {2000, 2100};
    sample(report+5, 2000, 2100);
    assert(ns::decodeSide(p, battery, s.pid, adjusted, report, sizeof report));
    assert(p.buttons == GIP_BTN_RB && !p.lt && p.rt == 1023 && !p.guide && !p.share);
    assert(!p.lx && !p.ly);
  }

  const int8_t bands[] = {0,0,1,1,1,2,2,3,3,3,-1,-1,-1,-1,-1,-1};
  for (int power = 0; power < 256; ++power) {
    report[1] = uint8_t(power);
    assert(ns::decodeSide(p, battery, ns::Left, cal, report, sizeof report));
    assert(battery == bands[(power >> 2) & 15]);
  }
}

static void verifyCalibration() {
  ns::Calibration cal;
  // A Pro right-stick record begins at +64, even when there are 11
  // bytes in the first read. Both Joy-Cons use the primary record.
  uint8_t spi[73]{};
  sample(spi, 2000, 2100);
  sample(spi+3, 1500, 1300);
  sample(spi+6, 1600, 1400);
  sample(spi+64, 2070, 2030);
  sample(spi+67, 1640, 1610);
  sample(spi+70, 1560, 1520);
  assert(ns::calibrate(cal, ns::Pro, spi, 11));
  Raw report{};
  sample(report+10, 2750, 1400);
  sample(report+13, 2070, 2030);
  auto p = check(ns::Pro, report, cal);
  assert(p.lx == 16384 && p.ly == 16384 && p.rx != 0 && p.ry != 0);
  assert(ns::calibrateRight(cal, spi+64, 9));
  p = check(ns::Pro, report, cal);
  assert(p.rx == 0 && p.ry == 0);
  ns::Calibration both;
  assert(ns::calibrate(both, ns::Pro, spi, sizeof spi));
  sample(report+10, 400, 3400);
  sample(report+13, 2890, 1270);
  p = check(ns::Pro, report, both);
  assert(p.lx == -32768 && p.ly == -32768 && p.rx == 16384 && p.ry == 16384);
  assert(ns::calibrate(cal, ns::Right, spi, 9));
  sample(report+13, 2000, 2100);
  p = check(ns::Right, report, cal);
  assert(p.lx == 0 && p.ly == 0);
  assert(!ns::calibrate(cal, ns::Right, spi, 8));
  assert(!ns::calibrate(cal, ns::Left, nullptr, 9));
  assert(!ns::calibrate(cal, 0x9999, spi, 9));
  memset(spi, 0xff, sizeof spi);
  assert(!ns::calibrate(cal, ns::Pro, spi, sizeof spi));
  memset(spi, 0, sizeof spi);
  assert(!ns::calibrate(cal, ns::Left, spi, 11));
  p = check(ns::Right, report, cal);
  assert(p.lx == 0 && p.ly == 0); // earlier calibration remains valid
}

static void verifyNotifications() {
  Raw report{};
  ns::Calibration cal;
  PadInput p{};
  int8_t battery = 2;
  p.buttons = GIP_BTN_A;
  assert(!ns::decode(p, battery, ns::Pro, cal, report, 62));
  assert(!ns::decode(p, battery, ns::Pro, cal, nullptr, 63));
  assert(!ns::decode(p, battery, 0x2009, cal, report, 63));
  assert(p.buttons == GIP_BTN_A && battery == 2);
  report[3] = 99;  // counter byte must not be interpreted as battery
  struct Gauge { uint16_t reading; int8_t band; };
  const Gauge cases[] = {
    {0,-1}, {2390,0}, {2815,0}, {3099,0}, {3100,1}, {3155,1}, {3165,1},
    {3170,2}, {3239,2}, {3240,3}, {3260,3}, {3685,3}, {4100,3}, {65535,-1}
  };
  const uint16_t devices[] = {ns::Pro, ns::Left, ns::Right};
  for (uint16_t pid : devices) {
    for (const auto &c : cases) {
      report[31] = uint8_t(c.reading);
      report[32] = uint8_t(c.reading >> 8);
      assert(ns::decode(p, battery, pid, cal, report, 63));
      assert(battery == c.band && !p.buttons && !p.lx && !p.ly && !p.rx && !p.ry);
    }
  }
}

int main() {
  verifyFaces();
  verifyPro();
  verifySideways();
  verifyNativeSides();
  verifyCalibration();
  verifyNotifications();
  puts("Switch 2 BLE common and native side input, calibration and battery tests passed.");
}
