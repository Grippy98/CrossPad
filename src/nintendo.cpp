// Switch 2 BLE central. NimBLE only posts events. The Arduino loop owns the
// connection state, NVS and player slots, alongside the Xbox radio and USB.
#ifdef TDONGLE_S3
#include "nintendo.h"
#include "nintendo_protocol.h"
#include "pairing.h"
#include "stats.h"
#include "dlog.h"
#include <NimBLEDevice.h>
#include <Preferences.h>
#include <esp_system.h>
#include <mbedtls/aes.h>
#include <mbedtls/platform_util.h>

namespace {
using namespace nintendo;
constexpr int maxLinks = 3;
constexpr uint16_t invalid = BLE_HS_CONN_HANDLE_NONE;
static_assert(CONFIG_BT_NIMBLE_MAX_CONNECTIONS >= maxLinks, "Need three BLE links");
Preferences prefs;
struct Peer { uint8_t address[6]; uint16_t pid; };
Peer known[MAX_PADS];
uint8_t saved;
using tdongle::Input;
Input mode = Input::Xbox;
bool bleReady;
uint8_t ourType, ourAddress[6];
RTC_NOINIT_ATTR uint32_t starting;
constexpr uint32_t startingMagic = 0x4e533242;
QueueHandle_t events;
volatile uint32_t drops;
uint32_t retryAt;
uint16_t scanning;
// NimBLE keeps the callback argument for the lifetime of each procedure.
// Pass an opaque value so callbacks never read the main loop's mutable state.
uintptr_t session = 1;
void *sessionToken() { return reinterpret_cast<void *>(session); }
struct Diagnostics {
  uint16_t pid, input;
  uint8_t phase, step, length, phy;
  uint32_t reports, failed;
} last;

enum class Kind : uint8_t { Found, Connect, Disconnect, Mtu, Characteristic, Discovered, Write, Notify };
struct Event {
  Kind kind;
  uintptr_t session;
  uint16_t conn, attr;
  int status;
  ble_addr_t address;
  Candidate candidate;
  int8_t rssi;
  Role role;
  uint8_t length, bytes[80];
};

enum class Phase : uint8_t { Empty, Connect, Mtu, Discover, Settle, Ack, Command, Input, Stream, Pause, Enable, Rate };
struct Link {
  Phase phase = Phase::Empty;
  uint16_t handle = invalid, input = 0, ack = 0, cmd = 0;
  uint16_t enable = 0, output = 0;
  uint8_t silent = 0;
  uint32_t nextOutput = 0;
  int slot = -1;
  Peer peer{};
  int8_t rssi = 0;
  uint32_t deadline = 0, lastRssi = 0;
  Calibration cal{};
  bool enrolling = false, received = false;
  Command command{};
  uint8_t step = 0, missed = 0;
  uint8_t local[16]{}, expected[16]{};
};
Link links[maxLinks];
Link *configuring;

int knownIndex(const Peer &peer) {
  for (int i=0; i<saved; ++i)
    if (known[i].pid == peer.pid && !memcmp(known[i].address, peer.address, 6)) return i;
  return -1;
}
void remember(const Peer &peer) {
  if (knownIndex(peer) >= 0 || saved >= MAX_PADS) return;
  known[saved] = peer;
  const size_t n = (saved+1) * sizeof(Peer);
  if (prefs.putBytes("peers", known, n) == n) ++saved;
  else dlog("Switch 2: failed to save controller");
}
bool elapsed(uint32_t now, uint32_t at) { return int32_t(now - at) >= 0; }
void expect(Link &l, Phase phase, uint32_t ms = 3000) {
  l.phase = phase;
  l.deadline = millis() + ms;
}
void release(Link &l, bool terminate) {
  if (configuring == &l) {
    last.phase = unsigned(l.phase);
    last.step = l.step;
  }
  if (terminate) {
    dlog("Switch 2: link timeout/error phase=%u step=%u", unsigned(l.phase), l.step);
    if (l.handle != invalid) ble_gap_terminate(l.handle, BLE_ERR_REM_USER_CONN_TERM);
    else if (ble_gap_conn_active()) ble_gap_conn_cancel();
  }
  if (l.slot >= 0) gip_nintendo_disconnect(l.slot);
  if (configuring == &l) configuring = nullptr;
  mbedtls_platform_zeroize(l.local, sizeof(l.local));
  l = Link{};
  retryAt = millis() + (terminate ? 900 : 200);
}
int post(Event &e, void *token) {
  e.session = reinterpret_cast<uintptr_t>(token);
  // One connect can be outstanding. Its completion carries the handle we
  // must close even if the user cancelled while the controller was joining.
  if ((e.kind != Kind::Connect && uxQueueSpacesAvailable(events) <= 1) ||
      !xQueueSend(events, &e, 0)) ++drops;
  return 0;
}
int gap(ble_gap_event *event, void *token) {
  Event e{};
  switch (event->type) {
    case BLE_GAP_EVENT_DISC: {
      const auto &d = event->disc;
      if (!advertisement(d.data, d.length_data, ourAddress, e.candidate)) return 0;
      e.kind = Kind::Found;
      e.address = d.addr;
      e.rssi = d.rssi;
      break;
    }
    case BLE_GAP_EVENT_CONNECT:
      e.kind = Kind::Connect;
      e.status = event->connect.status;
      e.conn = event->connect.conn_handle;
      break;
    case BLE_GAP_EVENT_DISCONNECT:
      e.kind = Kind::Disconnect;
      e.conn = event->disconnect.conn.conn_handle;
      break;
    case BLE_GAP_EVENT_NOTIFY_RX: {
      const auto &rx = event->notify_rx;
      const size_t n = OS_MBUF_PKTLEN(rx.om);
      if (n > sizeof(e.bytes) || os_mbuf_copydata(rx.om, 0, n, e.bytes)) return 0;
      e.kind = Kind::Notify;
      e.length = n;
      e.conn = rx.conn_handle;
      e.attr = rx.attr_handle;
      break;
    }
    default: return 0;
  }
  return post(e, token);
}
int mtuDone(uint16_t conn, const ble_gatt_error *error, uint16_t mtu, void *token) {
  Event e{};
  e.kind = Kind::Mtu;
  e.conn = conn;
  e.status = error->status;
  e.attr = mtu;
  return post(e, token);
}
int discovered(uint16_t conn, const ble_gatt_error *error, const ble_gatt_chr *c, void *token) {
  Event e{};
  e.conn = conn;
  if (!error->status && c) {
    if (c->uuid.u.type != BLE_UUID_TYPE_128) return 0;
    e.role = role(c->uuid.u128.value);
    if (e.role == Role::Other) return 0;
    e.attr = c->val_handle;
    e.kind = Kind::Characteristic;
  } else {
    e.kind = Kind::Discovered;
    e.status = error->status;
  }
  return post(e, token);
}
int written(uint16_t conn, const ble_gatt_error *error, ble_gatt_attr *attr, void *token) {
  Event e{};
  e.kind = Kind::Write;
  e.conn = conn;
  e.attr = attr ? attr->handle : 0;
  e.status = error->status;
  return post(e, token);
}
void subscribe(Link &l, Phase phase) {
  const uint8_t notify[] = {1,0};
  // Nintendo's native report has a rate descriptor following the CCCD.
  // https://github.com/ndeadly/switch2_controller_research/blob/master/bluetooth_interface.md
  const uint8_t rate[] = {0x85,0};
  const uint16_t attr = phase == Phase::Enable ? l.enable : phase == Phase::Ack ? l.ack+1 :
                        phase == Phase::Rate ? l.input+2 : l.input+1;
  expect(l, phase);
  ble_gap_conn_desc desc{};
  if (ble_gap_conn_find(l.handle, &desc) ||
      ble_gattc_write_flat(l.handle, attr, phase == Phase::Rate ? rate : notify, 2, written, sessionToken())) release(l, true);
}

// Use fresh host values for an explicit SYNC operation. Use the SDK's AES
// implementation for the protocol's confirmation, then clear transient data.
// Reconnecting a saved controller never changes its host association.
bool confirmation(Link &l, const uint8_t *remote, uint8_t *challenge) {
  uint8_t key[16], block[16];
  esp_fill_random(challenge, 16);
  for (int i=0; i<16; ++i) {
    key[15-i] = l.local[i] ^ remote[i];
    block[15-i] = challenge[i];
  }
  mbedtls_aes_context aes;
  mbedtls_aes_init(&aes);
  bool ok = mbedtls_aes_setkey_enc(&aes, key, 128) == 0 &&
            mbedtls_aes_crypt_ecb(&aes, MBEDTLS_AES_ENCRYPT, block, l.expected) == 0;
  mbedtls_aes_free(&aes);
  mbedtls_platform_zeroize(key, sizeof(key));
  mbedtls_platform_zeroize(l.local, sizeof(l.local));
  return ok;
}

void sendStep(Link &l) {
  if (l.step == firstPair && !l.enrolling) l.step = led;
  if (l.step > led) {
    uint8_t tx;
    ble_gap_read_le_phy(l.handle, &tx, &last.phy);
    subscribe(l, l.input == 0xe ? Phase::Rate : Phase::Input);
    return;
  }
  if (l.step < firstCal) l.command = setupStep(l.peer.pid, l.step);
  else if (l.step < firstPair) {
    if (l.peer.pid == Pro || l.step < firstCal+2) l.command = calibrationRead(l.step - firstCal);
    else {
      // Joy-Con 2 has no second stick. Use those two steps to switch from
      // the startup features to normal buttons, stick and sensor reporting.
      l.command = {0x0c, uint8_t(l.step == firstCal+2 ? 2 : 4), 4, {0x37}};
    }
  }
  else if (l.step == led) {
    const uint8_t player[] = {1,3,7,15};
    l.command = {9,7,8,{player[l.slot % 4]}};
  } else {
    if (!pairing_beacon_flag()) { release(l, true); return; }
    switch (l.step - firstPair) {
      case 0:
        l.command = {0x15,1,14,{0,2}};
        memcpy(l.command.data+2, ourAddress, 6);
        memcpy(l.command.data+8, ourAddress, 6);
        break;
      case 1:
        l.command = {0x15,4,17,{}};
        esp_fill_random(l.local, sizeof(l.local));
        memcpy(l.command.data+1, l.local, 16);
        break;
      case 2: break; // prepared by confirmation() on the previous reply
      case 3: l.command = {0x15,3,1,{0}}; break;
    }
  }
  uint8_t buf[28];
  const size_t n = l.command.encode(buf);
  expect(l, Phase::Command, 450);
  ble_gap_conn_desc desc{};
  if (!n || ble_gap_conn_find(l.handle, &desc) ||
      ble_gattc_write_no_rsp_flat(l.handle, l.cmd, buf, n)) release(l, true);
}

void advance(Link &l, const Event *reply) {
  if (reply && !l.command.matches(reply->bytes, reply->length)) return;
  const bool ok = reply && reply->bytes[1] == 1;
  if (!ok) last.failed |= 1u << l.step;
  if (!reply && ++l.missed >= 3) { release(l, true); return; }
  if (reply) l.missed = 0;
  if (l.step >= firstCal && l.step < firstPair && l.command.group == 2 && ok) {
    uint8_t index = l.step - firstCal;
    if (applyCalibration(l.cal, l.peer.pid, index, reply->bytes, reply->length) && !(index & 1))
      ++l.step; // valid user calibration, skip factory
  } else if (l.step >= firstPair && l.step < led) {
    if (!ok || reply->length < 9 || reply->bytes[8] != 1) { release(l, true); return; }
    if (l.step == firstPair+1) {
      l.command = {0x15,2,17,{}};
      if (reply->length < 25 || !confirmation(l, reply->bytes+9, l.command.data+1)) {
        release(l, true); return;
      }
    } else if (l.step == firstPair+2) {
      if (reply->length < 25 || memcmp(l.expected, reply->bytes+9, 16)) { release(l, true); return; }
      mbedtls_platform_zeroize(l.expected, sizeof(l.expected));
    } else if (l.step == firstPair+3) {
      // The controller now targets us on wake. Preserve that association
      // even if the first stream stalls, but only publish real player input.
      remember(l.peer);
    }
  }
  ++l.step;
  if (l.peer.pid == Pro) { sendStep(l); return; }
  if (l.step == firstCal+2) {
    // A raw Joy-Con 2 report selector follows the stick reads. Unlike
    // normal commands it doesn't have an eight-byte header or an ACK.
    const uint8_t selector[11] = {1,0,0,0,0,0,0,0,0,3,0x30};
    if (ble_gattc_write_no_rsp_flat(l.handle, l.cmd, selector, sizeof selector)) {
      release(l, true);
      return;
    }
  }
  expect(l, Phase::Pause, 10);  // space BLE commands without blocking other pads
}

void found(const Event &e) {
  if (configuring || !elapsed(millis(), retryAt)) return;
  Peer peer{};
  peer.pid = e.candidate.pid;
  memcpy(peer.address, e.address.val, 6);
  const bool remembered = knownIndex(peer) >= 0;
  if (e.candidate.sync ? !pairing_beacon_flag() || (!remembered && saved == MAX_PADS) : !remembered) return;
  Link *free = nullptr;
  for (auto &l : links) {
    if (l.phase == Phase::Empty) { if (!free) free = &l; }
    else if (!memcmp(peer.address, l.peer.address, 6)) return;
  }
  if (!free) return;
  Link &l = *free;
  if (scanning) { ble_gap_disc_cancel(); scanning = 0; }
  l.peer = peer;
  l.rssi = e.rssi;
  l.enrolling = e.candidate.sync;
  last = {};
  last.pid = peer.pid;
  dlog("Switch 2 %04x %s", l.peer.pid, l.enrolling ? "pairing" : "reconnecting");
  configuring = &l;
  expect(l, Phase::Connect, 4500);
  ble_gap_conn_params params{};
  params.scan_itvl = 32;
  params.scan_window = 16;
  params.itvl_min = params.itvl_max = 6; // 7.5 ms per link
  params.supervision_timeout = 400;
  params.max_ce_len = 4;
  if (ble_gap_connect(ourType, &e.address, 3500, &params, gap, sessionToken())) release(l, true);
}

void consume(Link &l, const Event &e) {
  switch (e.kind) {
    case Kind::Disconnect: release(l, false); return;
    case Kind::Mtu:
      if (l.phase != Phase::Mtu) return;
      expect(l, Phase::Discover);
      if (e.status || e.attr < CommonReportBytes + 3 ||
          ble_gattc_disc_all_chrs(l.handle, 1, 0xffff, discovered, sessionToken())) release(l, true);
      return;
    case Kind::Characteristic:
      if (l.phase != Phase::Discover) return;
      if (e.role == Role::Command) l.cmd = e.attr;
      if (e.role == Role::Enable) l.enable = e.attr;
      if ((e.role == Role::LeftOutput && l.peer.pid == Left) ||
          (e.role == Role::RightOutput && l.peer.pid == Right)) l.output = e.attr;
      if ((e.role == Role::Input && l.peer.pid == Pro) ||
          (e.role == Role::LeftInput && l.peer.pid == Left) ||
          (e.role == Role::RightInput && l.peer.pid == Right)) l.input = e.attr;
      if (e.role == Role::Response) l.ack = e.attr;
      return;
    case Kind::Discovered:
      if (l.phase != Phase::Discover) return;
      if (e.status != BLE_HS_EDONE || !l.cmd || !l.input || !l.ack) release(l, true);
      else expect(l, Phase::Settle, 500);
      return;
    case Kind::Write:
      if (l.phase == Phase::Enable) { subscribe(l, Phase::Ack); return; }
      if (l.phase == Phase::Rate) { subscribe(l, Phase::Input); return; }
      if (e.status) { release(l, true); return; }
      if (l.phase == Phase::Ack && e.attr == l.ack+1) sendStep(l);
      else if (l.phase == Phase::Input && e.attr == l.input+1) {
        last.input = l.input;
        l.nextOutput = millis();
        expect(l, Phase::Stream);
      }
      return;
    case Kind::Notify:
      if (e.attr == l.ack && l.phase == Phase::Command) advance(l, &e);
      else if (e.attr == l.input) {
        if (configuring == &l) {
          last.input = e.attr;
          last.length = e.length;
          ++last.reports;
        }
        if (l.phase != Phase::Stream) return;
        PadInput input{};
        int8_t battery = -1;
        const auto parse = l.peer.pid == Pro ? decode : decodeSide;
        if (!parse(input, battery, l.peer.pid, l.cal, e.bytes, e.length)) return;
        if (!l.received) {
          l.received = true;
          dlog("Switch 2 %04x receiving, slot=%d", l.peer.pid, l.slot);
          last.phase = unsigned(l.phase);
          last.step = l.step;
          configuring = nullptr;
          l.lastRssi = millis();
        }
        l.deadline = millis()+3000;
        stats_event();
        gip_nintendo_input(l.slot, input, battery, l.rssi);
      }
      return;
    default: return;
  }
}

// GAP cancellation can complete asynchronously. Keep the queue alive and
// finish retiring old handles before another scan can reuse them.
uint16_t closing[maxLinks];
uint8_t closingCount;
bool stopping;
void retire(uint16_t handle) {
  if (handle == invalid) return;
  for (int i=0; i<closingCount; ++i) if (closing[i] == handle) return;
  if (closingCount < maxLinks) closing[closingCount++] = handle;
  stopping = true;
}
void finishStop() {
  if (ble_gap_disc_active()) ble_gap_disc_cancel();
  if (ble_gap_conn_active()) ble_gap_conn_cancel();
  for (int i=closingCount-1; i>=0; --i) {
    if (ble_gap_conn_find(closing[i], nullptr)) closing[i] = closing[--closingCount];
    else ble_gap_terminate(closing[i], BLE_ERR_REM_USER_CONN_TERM);
  }
  stopping = closingCount || ble_gap_disc_active() || ble_gap_conn_active();
  retryAt = millis() + 100;
}
void stopInput() {
  if (!bleReady) return;
  ++session;
  scanning = 0;
  for (auto &l : links) {
    if (l.phase == Phase::Empty) continue;
    retire(l.handle);
    release(l, false); // neutralize the player immediately, preserve saved peers
  }
  finishStop();
}
void handleEvent(const Event &e) {
  if (!nintendo_enabled() || stopping || e.session != session) {
    if (e.kind == Kind::Connect && !e.status) retire(e.conn);
    return;
  }
  if (e.kind == Kind::Found) { found(e); return; }
  if (e.kind == Kind::Connect) {
    if (!configuring || configuring->phase != Phase::Connect) {
      if (!e.status) ble_gap_terminate(e.conn, BLE_ERR_REM_USER_CONN_TERM);
      return;
    }
    Link &l = *configuring;
    if (e.status) { release(l, false); return; }
    l.handle = e.conn;
    ble_gap_set_prefered_le_phy(l.handle, BLE_GAP_LE_PHY_2M_MASK, BLE_GAP_LE_PHY_2M_MASK, 0);
    ble_gap_conn_desc info{};
    if (ble_gap_conn_find(e.conn, &info) || memcmp(info.peer_ota_addr.val, l.peer.address, 6)) {
      release(l, true); return;
    }
    l.slot = gip_nintendo_connect(l.peer.address, l.peer.pid, l.rssi);
    expect(l, Phase::Mtu);
    if (l.slot < 0 || ble_gattc_exchange_mtu(e.conn, mtuDone, sessionToken())) release(l, true);
    return;
  }
  for (auto &l : links) if (l.handle == e.conn && l.handle != invalid) { consume(l, e); return; }
}

void scan(uint32_t now) {
  int active = 0;
  for (auto &l : links) if (l.phase != Phase::Empty) ++active;
  const auto window = scanWindow(pairing_beacon_flag(), gip_connected_count() != 0, active, saved,
                                 configuring || !elapsed(now, retryAt));
  if (scanning && !ble_gap_disc_active()) scanning = 0;
  if (window == scanning) return;
  if (scanning) { ble_gap_disc_cancel(); scanning = 0; }
  if (!window) return;
  ble_gap_disc_params p{};
  p.passive = 1;
  p.itvl = 160;
  p.window = window;
  if (!ble_gap_disc(ourType, BLE_HS_FOREVER, &p, gap, sessionToken())) scanning = window;
  else retryAt = now+500;
}
} // namespace

void nintendo_begin() {
  if (!prefs.begin("td-input", false)) return;
  const auto n = prefs.getBytesLength("peers");
  if (n && n <= sizeof(known) && n % sizeof(Peer) == 0 && prefs.getBytes("peers", known, n) == n)
    saved = n / sizeof(Peer);
  // Arduino Preferences stores the previous boolean as a UChar (0 or 1).
  // Do not select BLE-only until the central is ready to receive input.
  const auto requested = static_cast<Input>(prefs.getUChar("mixed", 1));
  // Initialize BLE before Wi-Fi even when booting Xbox-only. If either
  // crashed on startup, allow a recovery boot with no BLE stack at all.
  if (starting == startingMagic && esp_reset_reason() != ESP_RST_POWERON) {
    if (requested != Input::Xbox && !prefs.putUChar("mixed", 0)) dlog("Could not save Xbox-only recovery mode");
    mode = Input::Xbox;
    starting = 0;
    return;
  }
  starting = startingMagic;
  events = xQueueCreate(32, sizeof(Event));
  if (!events) return;
  NimBLEDevice::init("CrossPad");
  if (NimBLEDevice::setMTU(185) || ble_hs_id_infer_auto(0, &ourType) ||
      ble_hs_id_copy_addr(ourType, ourAddress, nullptr)) return;
  bleReady = true;
  mode = requested <= Input::Ble ? requested : Input::Mixed;
}
void nintendo_started() {
  starting = 0;
  dlog("Input=%s BLE ready=%d savedNS2=%u heap=%lu", tdongle::inputName(mode), bleReady, saved, (unsigned long)ESP.getFreeHeap());
}
tdongle::Input input_mode() { return mode; }
bool xbox_enabled() { return mode != Input::Ble; }
bool nintendo_ble_ready() { return bleReady; }
bool nintendo_enabled() { return mode != Input::Xbox && bleReady; }
bool input_save(tdongle::Input value) {
  if (value > Input::Ble || (value != Input::Xbox && !bleReady)) return false;
  if (mode == value) return true;
  if (prefs.putUChar("mixed", static_cast<uint8_t>(value)) != 1) return false;
  const bool xbox = value != Input::Ble;
  if (xbox != xbox_enabled() && !radio_set_enabled(xbox)) {
    if (!prefs.putUChar("mixed", static_cast<uint8_t>(mode))) dlog("Input mode rollback failed");
    return false;
  }
  const bool wasBle = nintendo_enabled();
  mode = value;
  if (!xbox) gip_drop_xbox();
  if (!nintendo_enabled()) stopInput();
  else if (!wasBle) retryAt = millis();
  return true;
}
uint8_t nintendo_count() { return saved; }
uint32_t nintendo_drops() { return drops; }
void nintendo_status(char *out, unsigned size) {
  snprintf(out, size, "Switch2 last=%04x phase=%u step=%u input=%04x len=%u startupReports=%lu phy=%u failed=%lx",
           last.pid, configuring ? unsigned(configuring->phase) : last.phase,
           configuring ? configuring->step : last.step, last.input, last.length, (unsigned long)last.reports,
           last.phy, (unsigned long)last.failed);
}
void nintendo_forget() {
  stopInput();
  if (!saved || prefs.remove("peers")) saved = 0;
}
void nintendo_tick() {
  if (!bleReady) return;
  Event event;
  for (int i=0; i<20 && xQueueReceive(events, &event, 0); ++i) handleEvent(event);
  const uint32_t now = millis();
  if (stopping) {
    if (elapsed(now, retryAt)) finishStop();
    return;
  }
  if (!nintendo_enabled()) return;
  for (auto &l : links) {
    if (l.phase == Phase::Empty) continue;
    if (elapsed(now, l.deadline)) {
      if (l.phase == Phase::Settle) subscribe(l, l.enable ? Phase::Enable : Phase::Ack);
      else if (l.phase == Phase::Pause) sendStep(l);
      else if (l.phase == Phase::Command) advance(l, nullptr);
      else release(l, true);
    } else if (l.phase == Phase::Stream && l.output && !l.received && l.silent < 8 && elapsed(now, l.nextOutput)) {
      // Silent output reports during startup, no motor pulses.
      const uint8_t frame[17] = {0, uint8_t(0x50 + l.silent++)};
      ble_gattc_write_no_rsp_flat(l.handle, l.output, frame, sizeof frame);
      l.nextOutput = now + 8;
    } else if (l.received && now - l.lastRssi >= 2500) {
      int8_t rssi;
      if (!ble_gap_conn_rssi(l.handle, &rssi) && rssi < 0) l.rssi = rssi;
      l.lastRssi = now;
    }
  }
  scan(now);
}
#endif
