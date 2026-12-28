// Exercise the firmware with a single mock NVS blob, including failed saves.
#include <cassert>
#include <cstdio>
#include <cstring>
#include <Preferences.h>
#include "remap.h"

static uint8_t blob[16];
static size_t length;
static bool openError, writeError;
static unsigned writes;

bool Preferences::begin(const char *name, bool ro) {
  assert(!strcmp(name, "crosspad") && !open);
  readOnly = ro;
  open = !openError && (!ro || length);
  return open;
}

size_t Preferences::getBytes(const char *key, void *out, size_t capacity) {
  assert(open && readOnly && !strcmp(key, "buttons-v1"));
  if (length > capacity) return 0;
  memcpy(out, blob, length);
  return length;
}

size_t Preferences::putBytes(const char *key, const void *data, size_t n) {
  assert(open && !readOnly && !strcmp(key, "buttons-v1") && n == sizeof blob);
  ++writes;
  if (writeError) return 0;
  memcpy(blob, data, n);
  length = n;
  return n;
}

static const uint8_t identity[] = {0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15};
static void expectMap(const uint8_t *map) {
  assert(!memcmp(remap_get(), map, sizeof identity));
}

static void persistence() {
  remap_begin();
  expectMap(identity);
  assert(!length && !writes);
  uint8_t map[16];
  memcpy(map, identity, sizeof map);
  map[0] = 1;
  map[1] = 0;
  assert(remap_save(map));
  expectMap(map);
  assert(writes == 1 && !memcmp(blob, map, sizeof map));
  remap_begin();
  expectMap(map);
  assert(remap_save(map) && writes == 1);

  uint8_t invalid[16] = {};
  invalid[15] = 17;
  assert(!remap_save(nullptr) && !remap_save(invalid) && writes == 1);
  openError = true;
  assert(!remap_save(identity) && writes == 1);
  openError = false;
  writeError = true;
  assert(!remap_save(identity) && writes == 2);
  writeError = false;
  expectMap(map);
  remap_begin();
  expectMap(map);

  // Broken saved data always falls back to identity without writing flash.
  for (length = 15; length <= 17; ++length) {
    blob[15] = 255;
    remap_begin();
    expectMap(identity);
    assert(writes == 2);
  }
  assert(remap_save(identity) && writes == 3);
  assert(length == sizeof identity && !memcmp(blob, identity, length));
}

static PadInput oneButton(unsigned id) {
  static const uint16_t masks[17] = {
    GIP_BTN_A, GIP_BTN_B, GIP_BTN_X, GIP_BTN_Y, GIP_BTN_LB, GIP_BTN_RB,
    GIP_BTN_VIEW, GIP_BTN_MENU, GIP_BTN_L3, GIP_BTN_R3, GIP_BTN_DUP,
    GIP_BTN_DDOWN, GIP_BTN_DLEFT, GIP_BTN_DRIGHT, 0, 0, 0
  };
  return {masks[id], 1023, 262, -32768, 32500, -4729, 137, id == 15, id == 14};
}

static void expectInput(const PadInput &a, const PadInput &b) {
  assert(a.buttons == b.buttons && a.guide == b.guide && a.share == b.share);
  assert(a.lt == b.lt && a.rt == b.rt && a.lx == b.lx && a.ly == b.ly);
  assert(a.rx == b.rx && a.ry == b.ry);
}

int main() {
  persistence();
  uint8_t map[16];
  for (int from = 0; from < 16; ++from) {
    memcpy(map, identity, sizeof map);
    const PadInput raw = oneButton(from);
    for (int to = 0; to <= 16; ++to) {
      map[from] = to;
      assert(remap_save(map));
      expectInput(remap_apply(raw), oneButton(to));
      expectInput(raw, oneButton(from));
      expectInput(remap_apply(oneButton(16)), oneButton(16));
    }
  }

  // Simultaneous inputs use the original sources. A swap cannot feed back,
  // and two inputs mapped to Guide keep Guide pressed until both release.
  memcpy(map, identity, sizeof map);
  map[0] = 14;
  map[14] = 0;
  map[15] = 14;
  map[1] = 16;
  assert(remap_save(map));
  remap_begin();
  const unsigned before = writes;
  PadInput raw = oneButton(0);
  raw.share = true;
  raw.guide = true;
  raw.buttons |= GIP_BTN_B | GIP_BTN_DLEFT;
  PadInput want = oneButton(0);
  want.buttons |= GIP_BTN_DLEFT;
  want.guide = true;
  expectInput(remap_apply(raw), want);
  expectInput(remap_apply(oneButton(15)), oneButton(14));
  expectInput(remap_apply(oneButton(0)), oneButton(14));
  assert(writes == before);
  assert(remap_save(identity));
  remap_begin();
  expectInput(remap_apply(raw), raw);
  puts("CrossPad remap passed: 272 routes, chords, analog values, persistence and failed saves");
}
