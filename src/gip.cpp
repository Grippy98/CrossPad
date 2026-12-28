// Per-controller GIP (Game Input Protocol) state machine, modelled on xone.
// Everything here runs on the main protocol task.
#include "gip.h"
#include "pairing.h"
#include "rumble.h"

#define CHUNK_MAX 640

// GIP command ids
#define C_ACK 0x01
#define C_ANNOUNCE 0x02
#define C_STATUS 0x03
#define C_IDENTIFY 0x04
#define C_POWER 0x05
#define C_VKEY 0x07
#define C_RUMBLE 0x09
#define C_LED 0x0a
#define C_INPUT 0x20
// option bits
#define O_ACKREQ 0x10
#define O_INTERNAL 0x20
#define O_CHUNK_START 0x40
#define O_CHUNK 0x80

struct Priv {
  uint8_t seq;
  uint8_t chunk[CHUNK_MAX];
  uint32_t chunkTotal;
  uint8_t chunkCmd;
  bool chunkActive, identStarted, identDone, powered;
  uint8_t identTries, lastAnySeq;
  bool haveAnySeq;
  uint32_t lastIdent, lastAssocResp, lastLed, identSince, lastRestart;
  volatile bool dropReq;
  volatile bool ledDirty;
  uint8_t ledMode, ledBright;
};

static Pad pads[MAX_PADS];
static Priv priv[MAX_PADS];
static MotorOutput motors[MAX_PADS];
static PadListener listener;
static volatile bool dbg = false;
void gip_set_debug(bool on) { dbg = on; }

extern void gipLogRx(int, uint8_t, uint8_t, uint8_t, uint32_t, uint32_t);
extern void gipLogTx(int, uint8_t, uint8_t, uint8_t, int, bool);
#define Serial0Log gipLogRx
#define TxLog gipLogTx

static int findPad(const uint8_t *mac, bool nintendo = false) {
  for (int i = 0; i < MAX_PADS; i++)
    if (pads[i].stage != PAD_FREE && pads[i].nintendo == nintendo && !memcmp(pads[i].mac, mac, 6)) return i;
  return -1;
}

static int allocSlot(int preferred = -1) {
  if (preferred >= 0 && preferred < MAX_PADS && pads[preferred].stage == PAD_FREE) return preferred;
  for (int i = 0; i < MAX_PADS; i++) if (pads[i].stage == PAD_FREE) return i;
  return -1;
}

static bool activeSlot(int slot, bool nintendo) {
  return slot >= 0 && slot < MAX_PADS && pads[slot].stage != PAD_FREE && pads[slot].nintendo == nintendo;
}

static uint8_t nextSeq(int i) {
  uint8_t s = priv[i].seq++;
  if (!priv[i].seq) priv[i].seq = 1;
  return s ? s : 1;
}

static bool sendGip(int i, uint8_t cmd, uint8_t opt, const uint8_t *pl, int plen, int seq = 0) {
  uint8_t b[4 + 32];
  if (plen > 32) return false;
  b[0] = cmd; b[1] = opt; b[2] = seq ? seq : nextSeq(i); b[3] = plen;
  if (plen) memcpy(b + 4, pl, plen);
  bool ok = radio_send_qos(pads[i].mac, b, 4 + plen);
  if (dbg) TxLog(i, cmd, opt, b[2], plen, ok);
  return ok;
}

static void sendAck(int i, uint8_t cmd, uint8_t seq, uint16_t len, uint16_t rem) {
  uint8_t pl[9] = {0, cmd, O_INTERNAL, (uint8_t)len, (uint8_t)(len >> 8), 0, 0, (uint8_t)rem, (uint8_t)(rem >> 8)};
  sendGip(i, C_ACK, O_INTERNAL, pl, 9, seq);
}

static void sendIdentify(int i) { sendGip(i, C_IDENTIFY, O_INTERNAL, nullptr, 0); }
static void sendPowerOn(int i) { uint8_t pl[1] = {0x00}; sendGip(i, C_POWER, O_INTERNAL, pl, 1); }
static void sendLed(int i, uint8_t mode, uint8_t br) { uint8_t pl[3] = {0, mode, br}; sendGip(i, C_LED, O_INTERNAL, pl, 3); }
static bool sendRumble(int i) {
  uint8_t payload[9];
  motors[i].payload(payload);
  bool ok = sendGip(i, C_RUMBLE, 0, payload, sizeof(payload));
  if (!ok) ++pads[i].motorTxErrors;
  else if (motors[i].active()) ++pads[i].motorPackets;
  else ++pads[i].motorStops;
  return ok;
}

static void flushPending(int i, bool awake = true);
static void notify(int i, PadEvent ev) { if (listener) listener(i, ev); }

static void becomeReady(int i) {
  Pad &p = pads[i];
  if (p.stage == PAD_READY) return;
  p.stage = PAD_READY;
  if (!priv[i].powered) { sendPowerOn(i); priv[i].powered = true; }
  motors[i].reset(true, millis());
  sendRumble(i);  // clear any old motor state
  sendLed(i, 1, priv[i].ledBright ? priv[i].ledBright : 20);
  notify(i, PADEV_READY);
}

static void dropPad(int i) {
  Pad &p = pads[i];
  if (p.stage == PAD_FREE) return;
  motors[i].reset(false, millis());
  memset(&p.in, 0, sizeof(p.in));
  p.stage = PAD_FREE;
  radio_register(i, nullptr);
  notify(i, PADEV_DISCONNECTED);
}

static void resetPriv(int i) {
  uint8_t keepBr = priv[i].ledBright;
  memset(&priv[i], 0, sizeof(Priv));
  priv[i].seq = 1;
  priv[i].ledBright = keepBr;
}

static uint16_t u16(const uint8_t *p) { return p[0] | (p[1] << 8); }

static int gipVarint(const uint8_t *p, int n, uint32_t *out) {
  uint32_t v = 0; int i = 0;
  for (; i < 4 && i < n; i++) { v |= (uint32_t)(p[i] & 0x7f) << (7 * i); if (!(p[i] & 0x80)) { i++; break; } }
  *out = v; return i;
}

static void countInput(Pad &p) {
  uint32_t now = millis();
  if (p.inputCount) {
    uint32_t d = now - p.lastInputAt;
    int b = d < 10 ? 0 : d < 20 ? 1 : d < 40 ? 2 : d < 80 ? 3 : d < 160 ? 4 : 5;
    p.inHist[b]++;
  }
  p.inputCount++;
  p.lastInputAt = now;
}

static void onInput(int i, const uint8_t *pl, uint32_t plen) {
  Pad &p = pads[i];
  if (plen < 14) return;
  p.in.buttons = u16(pl);
  p.in.lt = u16(pl + 2);
  p.in.rt = u16(pl + 4);
  p.in.lx = (int16_t)u16(pl + 6);
  p.in.ly = (int16_t)~u16(pl + 8);   // GIP Y is up-positive; HID wants up-negative
  p.in.rx = (int16_t)u16(pl + 10);
  p.in.ry = (int16_t)~u16(pl + 12);
  if (plen == 44) p.in.share = pl[18] & 1;  // Series controllers: share byte at len-26
  countInput(p);
  if (p.stage != PAD_READY) becomeReady(i);   // reconnect without re-announce
}

static void handlePacket(int i, uint8_t cmd, uint8_t opt, uint8_t seq, uint32_t plen, uint32_t coff, const uint8_t *pl) {
  Pad &p = pads[i];
  Priv &v = priv[i];
  if (!(opt & O_CHUNK)) {          // the controller numbers all its packets with one counter
    if (v.haveAnySeq && seq != v.lastAnySeq) {
      uint8_t exp = v.lastAnySeq + 1; if (!exp) exp = 1;
      uint8_t gap = (uint8_t)(seq - exp);
      if (gap && gap < 64) p.inputGaps += gap;
    }
    v.lastAnySeq = seq; v.haveAnySeq = true; p.gipSeen++;
  }
  if (dbg && cmd != C_INPUT) Serial0Log(i, cmd, opt, seq, plen, coff);
  if (opt & O_CHUNK_START) { v.chunkTotal = coff; coff = 0; v.chunkCmd = cmd; v.chunkActive = v.chunkTotal <= CHUNK_MAX; }
  if (opt & O_CHUNK) {
    if (!v.chunkActive || cmd != v.chunkCmd) return;
    if (plen) {
      uint32_t endo = coff + plen;
      if (endo <= CHUNK_MAX) memcpy(v.chunk + coff, pl, plen);
      if ((opt & O_ACKREQ) || endo == v.chunkTotal) sendAck(i, cmd, seq, endo, v.chunkTotal - endo);
    } else {
      v.chunkActive = false;       // empty chunk = transfer complete
      if (cmd == C_IDENTIFY) {
        v.identDone = true; p.identified = true;
        becomeReady(i);
        sendPowerOn(i);                                   // xone order: identify -> power on -> LED ...
        sendLed(i, 1, v.ledBright ? v.ledBright : 20);
      }
    }
    return;
  }
  if (opt & O_ACKREQ) sendAck(i, cmd, seq, plen, 0);
  switch (cmd) {
    case C_ANNOUNCE:
      if (plen >= 12) { p.vid = u16(pl + 8); p.pid = u16(pl + 10); }
      // The controller (re)started its GIP session (e.g. it was power-cycled while we stayed associated):
      // forget what we thought we knew and run the handshake again.
      if ((p.stage == PAD_READY || v.identDone) && millis() - v.lastRestart > 3000) {
        v.lastRestart = millis();
        motors[i].reset(false, v.lastRestart);
        v.identStarted = v.identDone = v.powered = v.chunkActive = false;
        v.identTries = 0; v.haveAnySeq = false;
        p.identified = false;
        p.stage = PAD_IDENT; v.identSince = millis();
      }
      if (p.stage < PAD_IDENT) { p.stage = PAD_IDENT; v.identSince = millis(); }
      if (!v.identStarted && millis() - v.lastIdent > 500) { v.lastIdent = millis(); sendIdentify(i); }
      break;
    case C_STATUS:
      if (plen >= 1) { p.battRaw = pl[0]; p.battType = (pl[0] >> 2) & 3; p.battLevel = pl[0] & 3; p.battKnown = true; }
      break;
    case C_VKEY:
      if (plen >= 2 && pl[1] == 0x5b) {
        bool down = pl[0] != 0;
        p.in.guide = down;
        notify(i, down ? PADEV_GUIDE_DOWN : PADEV_GUIDE_UP);
      }
      break;
    case C_INPUT:
      onInput(i, pl, plen);
      break;
    case C_IDENTIFY: v.identStarted = true; break;
    default: break;
  }
}

static void handleGipFrame(int i, const uint8_t *g, int gl) {
  while (gl > 4) {
    uint8_t cmd = g[0], opt = g[1], seq = g[2];
    uint32_t plen = 0, coff = 0;
    int h = 3 + gipVarint(g + 3, gl - 3, &plen);
    if (opt & O_CHUNK) h += gipVarint(g + h, gl - h, &coff);
    if ((int)(h + plen) > gl) break;
    if (cmd == C_IDENTIFY) priv[i].identStarted = true;
    handlePacket(i, cmd, opt, seq, plen, coff, g + h);
    g += h + plen;
    gl -= h + plen;
  }
}

static void sendAssocResp(int i) {
  static const uint8_t body[14] = {0x00, 0x00, 0x10, 0x01, 0x00, 0x0f, 0, 0, 0, 0, 0, 0, 0, 0};
  radio_send_mgmt(0x10, pads[i].mac, body, sizeof(body));
}

static void flushPending(int i, bool awake) {
  Priv &v = priv[i];
  if (pads[i].stage != PAD_READY || pads[i].nintendo) return;
  const uint32_t now = millis();
  MotorOutput &m = motors[i];
  if (m.due(now) && m.canSend(now, awake)) m.submitted(now, sendRumble(i));
  if (m.waiting()) radio_set_pending_tx(i, true);
  if (v.ledDirty && (awake || now - v.lastLed >= 150)) {
    v.ledDirty = false;
    v.lastLed = now;
    sendLed(i, v.ledMode, v.ledBright);
  }
}

void gip_begin(PadListener l) { listener = l; for (int i = 0; i < MAX_PADS; i++) priv[i].seq = 1; }

void gip_handle(const RadioEvent &ev) {
  if (ev.kind == EV_ASSOC) {
    if (!pairing_allows(ev.mac)) return;
    int i = findPad(ev.mac);
    bool fresh = false;
    if (i < 0) {
      i = allocSlot(pairing_index(ev.mac));
      if (i < 0) return;
      fresh = true;
    }
    Pad &p = pads[i];
    pairing_add(ev.mac);
    if (fresh) {
      uint32_t assocs = 0;
      memset(&p, 0, sizeof(p));
      memcpy(p.mac, ev.mac, 6);
      p.connectedAt = millis();
      resetPriv(i);
      p.assocCount = assocs;
      radio_register(i, ev.mac);
      p.stage = PAD_ASSOC;
      notify(i, PADEV_CONNECTED);
    } else if (p.stage != PAD_READY) {
      resetPriv(i);
      p.stage = PAD_ASSOC;
    }
    p.assocCount++;
    p.rssi = ev.rssi;
    p.channel = ev.channel;
    if (millis() - priv[i].lastAssocResp > 40) { priv[i].lastAssocResp = millis(); sendAssocResp(i); }
  } else if (ev.kind == EV_PAIRREQ) {
    if (!pairing_active()) return;
    static const uint8_t body[11] = {0x70, 0x02, 0x00, 0x45, 0x55, 0x01, 0x0f, 0x8f, 0xff, 0x87, 0x1f};
    if (radio_send_mgmt(0x70, ev.mac, body, sizeof(body))) {
      pairing_add(ev.mac);
      pairing_paired_one();
    }
  } else if (ev.kind == EV_NULL) {
    int i = findPad(ev.mac);
    if (i >= 0) flushPending(i);
  } else if (ev.kind == EV_GIP) {
    int i = findPad(ev.mac);
    if (i < 0) return;
    pads[i].rssi = ev.rssi;
    handleGipFrame(i, ev.data, ev.len);
    flushPending(i);
  }
}

void gip_tick() {
  uint32_t now = millis();
  for (int i = 0; i < MAX_PADS; i++) {
    Pad &p = pads[i];
    if (p.stage == PAD_FREE || p.nintendo) continue;
    if (now - radio_last_rx(i) > PAD_TIMEOUT_MS) { dropPad(i); continue; }
    Priv &v = priv[i];
    if (v.dropReq) { v.dropReq = false; dropPad(i); continue; }
    // Identification is optional (input flows without it): don't let a stalled handshake block the pad.
    if (p.stage == PAD_IDENT && now - v.identSince > 1500) becomeReady(i);
    if (!v.identDone && v.identTries < 6 && now - v.lastIdent > 1200 && now - p.connectedAt > 800) { v.lastIdent = now; v.identTries++; sendIdentify(i); }
    if (p.stage == PAD_READY) flushPending(i, false);
  }
}

const Pad &gip_pad(int slot) { return pads[slot]; }
int gip_connected_count() { int n = 0; for (int i = 0; i < MAX_PADS; i++) if (pads[i].stage == PAD_READY) n++; return n; }

void gip_drop_xbox() {
  for (int i = 0; i < MAX_PADS; ++i) {
    if (!activeSlot(i, false)) continue;
    dropPad(i);
    resetPriv(i);
    if (pads[i].stage == PAD_FREE) pads[i] = {};
  }
}

int gip_nintendo_connect(const uint8_t *mac, uint16_t pid, int8_t rssi) {
  if (!mac) return -1;
  int slot = findPad(mac, true);
  if (slot >= 0) return pads[slot].pid == pid ? slot : -1;
  slot = allocSlot();
  if (slot < 0) return -1;
  Pad &p = pads[slot];
  p = {};
  p.nintendo = true;
  memcpy(p.mac, mac, sizeof(p.mac));
  p.vid = 0x057e;
  p.pid = pid;
  p.rssi = rssi;
  p.connectedAt = millis();
  p.assocCount = 1;
  p.stage = PAD_ASSOC;
  notify(slot, PADEV_CONNECTED);
  return slot;
}

void gip_nintendo_input(int slot, const PadInput &input, int8_t battery, int8_t rssi) {
  if (!activeSlot(slot, true)) return;
  Pad &p = pads[slot];
  bool guideChanged = input.guide != p.in.guide;
  p.in = input;
  p.rssi = rssi;
  p.battKnown = battery >= 0 && battery <= 3;
  p.battType = p.battKnown ? 1 : 0;  // battery-powered in the shared display/report format
  p.battLevel = p.battKnown ? battery : 0;
  countInput(p);
  if (p.stage != PAD_READY) {
    p.stage = PAD_READY;
    notify(slot, PADEV_READY);
  }
  if (guideChanged) notify(slot, input.guide ? PADEV_GUIDE_DOWN : PADEV_GUIDE_UP);
}

void gip_nintendo_disconnect(int slot) {
  if (!activeSlot(slot, true)) return;
  Pad &p = pads[slot];
  p.in = {};
  p.stage = PAD_FREE;
  notify(slot, PADEV_DISCONNECTED);  // keep identity available to the event logger
  if (p.stage == PAD_FREE) p = {};
}

void gip_rumble(int slot, uint8_t l, uint8_t r, uint8_t lt, uint8_t rt) {
  if (slot < 0 || slot >= MAX_PADS) return;
  motors[slot].request(l, r, lt, rt);
}

bool gip_rumbling(int slot) {
  return activeSlot(slot, false) && motors[slot].active();
}

void gip_led(int slot, uint8_t mode, uint8_t brightness) {
  if (!activeSlot(slot, false)) return;
  priv[slot].ledMode = mode; priv[slot].ledBright = brightness; priv[slot].ledDirty = true; radio_set_pending_tx(slot, true);
}

void gip_disconnect(int slot) { if (activeSlot(slot, false)) priv[slot].dropReq = true; }

// Diagnostics: send a rumble/LED packet with the ACK-request flag set and see whether the controller acknowledges it.
void gip_test_ack(int slot, int what) {
  if (!activeSlot(slot, false)) return;
  if (what == 0) {
    uint8_t pl[9] = {0, 0x0f, 0, 0, 65, 65, 40, 0, 0};
    sendGip(slot, C_RUMBLE, O_ACKREQ, pl, 9);
  } else if (what == 1) {
    uint8_t pl[9] = {0, 0x0f, 0, 0, 65, 65, 40, 0, 0};
    sendGip(slot, C_RUMBLE, O_INTERNAL | O_ACKREQ, pl, 9);
  } else {
    uint8_t pl[3] = {0, 2, 20};
    sendGip(slot, C_LED, O_INTERNAL | O_ACKREQ, pl, 3);
  }
}
