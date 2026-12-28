// Host test of the real slot table with a fake clock and Xbox radio.
#include <cassert>
#include "gip.h"
#include "pairing.h"

static uint32_t now = 100;
static int events[MAX_PADS][PADEV_INPUT + 1];
static int pairingCalls, packets, pending;
static int xbox = -1;
static uint32_t lastRx;

uint32_t millis() { return now; }
void gipLogRx(int, uint8_t, uint8_t, uint8_t, uint32_t, uint32_t) {}
void gipLogTx(int, uint8_t, uint8_t, uint8_t, int, bool) {}
int pairing_index(const uint8_t *) { ++pairingCalls; return 0; }
bool pairing_allows(const uint8_t *) { ++pairingCalls; return true; }
bool pairing_add(const uint8_t *) { ++pairingCalls; return true; }
bool pairing_active() { ++pairingCalls; return false; }
void pairing_paired_one() { assert(false); }

void radio_register(int slot, const uint8_t *mac) {
  assert(!gip_pad(slot).nintendo);
  assert(mac ? xbox == -1 : xbox == slot);
  xbox = mac ? slot : -1;
  lastRx = now;
}
uint32_t radio_last_rx(int slot) { assert(slot == xbox); return lastRx; }
void radio_set_pending_tx(int slot, bool) { assert(slot == xbox); ++pending; }
bool radio_send_qos(const uint8_t *mac, const uint8_t *, int) {
  assert(xbox >= 0 && mac == gip_pad(xbox).mac);
  ++packets;
  return true;
}
bool radio_send_mgmt(uint8_t, const uint8_t *mac, const uint8_t *, int) {
  return radio_send_qos(mac, nullptr, 0);
}

static void onPad(int i, PadEvent event) {
  const Pad &p = gip_pad(i);
  assert(event != PADEV_INPUT); // no per-report log traffic
  ++events[i][event];
  if (event == PADEV_CONNECTED) assert(p.stage == PAD_ASSOC);
  if (event == PADEV_READY) assert(p.stage == PAD_READY && p.inputCount == 1);
  if (event == PADEV_GUIDE_DOWN) assert(p.in.guide);
  if (event == PADEV_GUIDE_UP) assert(!p.in.guide);
  if (event == PADEV_DISCONNECTED) {
    assert(p.stage == PAD_FREE && !p.in.buttons && !p.in.share && !p.in.guide);
    assert(!p.in.lx && !p.in.ly && !p.in.rx && !p.in.ry && !p.in.lt && !p.in.rt);
    if (p.nintendo) assert(p.pid && p.vid == 0x057e);
  }
}

int main() {
  gip_begin(onPad);
  RadioEvent ev = {};
  ev.mac[0] = 0x80;
  ev.rssi = -70;
  ev.len = 18;
  ev.data[0] = 0x20; // GIP input
  ev.data[2] = 1;
  ev.data[3] = 14;
  ev.data[4] = GIP_BTN_B;
  PadInput report = {GIP_BTN_A, 1023, 20, 11, -22, -33, 44, true, true};

  assert(gip_nintendo_connect(nullptr, 0x2069, -42) == -1);
  gip_nintendo_disconnect(MAX_PADS);
  gip_nintendo_input(-1, report, 3, -42);
  const int n = gip_nintendo_connect(ev.mac, 0x2069, -42);
  assert(n == 0 && gip_connected_count() == 0);
  const Pad &p = gip_pad(n);
  assert(p.nintendo && p.vid == 0x057e && p.pid == 0x2069 && p.rssi == -42);
  assert(p.connectedAt == now && p.assocCount == 1 && !memcmp(p.mac, ev.mac, 6));
  assert(gip_nintendo_connect(ev.mac, 0x2069, -42) == n && events[n][PADEV_CONNECTED] == 1);

  // Stray radio data, commands and timeouts must never affect a BLE player.
  ev.kind = EV_GIP;
  gip_handle(ev);
  now += PAD_TIMEOUT_MS + 1;
  gip_tick();
  assert(p.stage == PAD_ASSOC && !p.inputCount);
  gip_nintendo_input(n, report, 3, -45);
  assert(gip_connected_count() == 1 && p.rssi == -45 && p.battKnown && p.battLevel == 3);
  assert(p.in.buttons == GIP_BTN_A && p.in.lt == 1023 && p.in.ly == -22 && p.in.share);
  now += 8;
  gip_nintendo_input(n, report, 2, -44);
  report.guide = false;
  now += 16;
  gip_nintendo_input(n, report, -1, -44);
  assert(!p.battKnown && !p.battLevel && p.inputCount == 3 && p.lastInputAt == now);
  assert(p.inHist[0] == 1 && p.inHist[1] == 1 && p.gipSeen == 0);
  assert(events[n][PADEV_READY] == 1 && events[n][PADEV_GUIDE_DOWN] == 1 && events[n][PADEV_GUIDE_UP] == 1);
  gip_led(n, 1, 20);
  gip_rumble(n, 40, 40, 0, 0);
  gip_test_ack(n, 1);
  gip_disconnect(n);
  ev.kind = EV_NULL;
  gip_handle(ev);
  gip_tick();
  assert(p.stage == PAD_READY && !pairingCalls && !packets && !pending && xbox == -1);

  // An Xbox with the same address and preferred slot must get its own slot.
  ev.kind = EV_ASSOC;
  gip_handle(ev);
  assert(xbox == 1 && pairingCalls > 0 && !gip_pad(xbox).nintendo);
  ev.kind = EV_GIP;
  gip_handle(ev);
  assert(gip_connected_count() == 2 && gip_pad(xbox).in.buttons == GIP_BTN_B);
  assert(p.in.buttons == GIP_BTN_A && p.inputCount == 3 && p.rssi == -44);
  gip_rumble(xbox, 20, 10, 0, 0);
  gip_tick();
  assert(pending && packets);
  now += PAD_TIMEOUT_MS + 1;
  gip_tick();
  assert(xbox == -1 && gip_connected_count() == 1 && p.stage == PAD_READY);

  report.guide = true;
  gip_nintendo_input(n, report, 0, -44);
  assert(p.battKnown && p.battLevel == 0);
  gip_nintendo_disconnect(n);
  gip_nintendo_disconnect(n);
  gip_nintendo_input(n, report, 3, -45);
  assert(events[n][PADEV_DISCONNECTED] == 1 && !p.inputCount && !p.nintendo && !p.pid);
  assert(!gip_connected_count());

  // Stale BLE calls cannot affect an Xbox that took the vacated slot.
  ev.kind = EV_ASSOC;
  gip_handle(ev);
  assert(xbox == n);
  gip_nintendo_input(n, report, 3, -45);
  gip_nintendo_disconnect(n);
  assert(p.stage == PAD_ASSOC && !p.inputCount);
  gip_disconnect(xbox);
  gip_tick();
  assert(xbox == -1);

  // Full reservations, including links that disconnect before any report.
  for (int i = 0; i < MAX_PADS; ++i) {
    ev.mac[5] = i;
    assert(gip_nintendo_connect(ev.mac, i % 2 ? 0x2066 : 0x2067, -50) == i);
  }
  ev.mac[5] = MAX_PADS;
  assert(gip_nintendo_connect(ev.mac, 0x2069, -50) == -1);
  gip_handle(ev);
  assert(xbox == -1);
  for (int i = 0; i < MAX_PADS; ++i) {
    int before = events[i][PADEV_DISCONNECTED];
    gip_nintendo_disconnect(i);
    gip_nintendo_disconnect(i);
    assert(events[i][PADEV_DISCONNECTED] == before + 1 && gip_pad(i).stage == PAD_FREE);
  }
}
