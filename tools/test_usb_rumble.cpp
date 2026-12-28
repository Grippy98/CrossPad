#include <cassert>
#include <cstdio>
#include "usb_rumble.h"
#include "rumble.h"
#include <cstring>

using namespace usb_rumble;

static void expect(const Command &cmd, int slot, int left, int right, int lt, int rt) {
  assert(cmd.slot == slot && cmd.left == left && cmd.right == right);
  assert(cmd.lt == lt && cmd.rt == rt);
}

static void schedule() {
  MotorOutput m;
  // Start close to the uptime wrap boundary. A request must be ignored
  // until an Xbox controller occupies the slot.
  const uint32_t start = UINT32_MAX - 19;
  m.request(25, 26, 20, 21);
  assert(!m.due(start));
  m.reset(true, start);
  m.request(12, 13, 14, 15);
  m.request(40, 60, 80, 255);
  assert(!m.due(start+9) && m.waiting());
  assert(m.due(start+10) && m.canSend(start+10, true));
  assert(!m.canSend(start+10, false));
  assert(m.canSend(start+29, false));
  uint8_t body[9];
  m.payload(body);
  const uint8_t effect[] = {0,15,80,100,40,60,30,0,0};
  assert(!memcmp(body, effect, 9));
  m.submitted(start+10, false);
  assert(!m.due(start+19) && m.due(start+20));
  m.submitted(start+20, true);
  assert(!m.due(start+139) && m.due(start+140));
  m.submitted(start+140, true);
  m.request(0,0,0,0);
  assert(m.due(start+150) && !m.active());
  m.payload(body);
  const uint8_t stop[] = {0,15,0,0,0,0,0,0,0};
  assert(!memcmp(body, stop, 9));
  m.submitted(start+150, true);
  assert(!m.due(start+174) && m.due(start+175));
  m.submitted(start+175, true);
  assert(!m.due(start+500) && !m.waiting());
  m.request(50,50,0,0);
  assert(m.due(900) && m.active());
  m.submitted(900,true);
  assert(m.due(10900) && !m.active());
  m.reset(true,11000);
  m.request(50,50,0,0);
  for (int i=1; i<=6; i++) {
    assert(m.due(11000+i*10));
    m.submitted(11000+i*10,false);
  }
  assert(!m.waiting() && !m.active() && !m.due(12000));
  m.request(100,100,0,0);
  m.reset(false,12000);
  assert(!m.due(13000));
}

int main() {
  schedule();
  Command cmd{};
  for (int i = 0; i <= 255; ++i) {
    const int level = percent(i);
    assert(level <= 100 && level * 255 - i * 100 >= -127 && level * 255 - i * 100 <= 127);
    if (i) assert(level >= percent(i - 1));
  }

  // Interrupt OUT after USBHID separates the report ID.
  const uint8_t wire[] = {1, 185, 160, 0, 0};
  assert(hid(cmd, 4, wire[0], wire + 1, sizeof wire - 1));
  expect(cmd, 0, 73, 63, 0, 0);

  // Numbered control SET_REPORT arrives with its ID already stripped.
  const uint8_t controls[] = {8, 255, 128, 64};
  assert(hid(cmd, 8, 8, controls, sizeof controls));
  expect(cmd, 7, 3, 100, 50, 25);
  assert(!hid(cmd, 4, 0, controls, 4));
  assert(!hid(cmd, 4, 5, controls, 4));
  assert(!hid(cmd, 4, 1, nullptr, 4));
  assert(!hid(cmd, 4, 1, wire, 5));
  for (int n = 0; n < 4; ++n) assert(!hid(cmd, 4, 1, controls, n));
  expect(cmd, 7, 3, 100, 50, 25);
  const uint8_t stop[4] = {};
  assert(hid(cmd, 4, 3, stop, 4));
  expect(cmd, 2, 0, 0, 0, 0);

  // XInput routes by the mapped radio slot, including slots beyond player 4.
  uint8_t report[32] = {0, 8, 0, 255, 128};
  assert(xinput(cmd, 6, 8, report, 8));
  expect(cmd, 6, 100, 50, 0, 0);
  for (int n = 0; n < 8; ++n) assert(!xinput(cmd, 0, 8, report, n));
  assert(!xinput(cmd, 0, 8, nullptr, 8));
  assert(!xinput(cmd, -1, 8, report, 8));
  assert(!xinput(cmd, 8, 8, report, 8));
  const uint8_t led[8] = {1, 3, 2};
  assert(!xinput(cmd, 0, 8, led, sizeof led));
  for (int i = 0; i < 3; ++i) {
    report[i] ^= 1;
    assert(!xinput(cmd, 0, 8, report, 8));
    report[i] ^= 1;
  }
  expect(cmd, 6, 100, 50, 0, 0);
  report[3] = report[4] = 0;
  assert(xinput(cmd, 1, 8, report, sizeof report));
  expect(cmd, 1, 0, 0, 0, 0);
  puts("USB rumble reports passed");
}
