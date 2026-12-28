#ifdef TDONGLE_S3
#include "remap.h"
#include <Preferences.h>
#include <string.h>

namespace {
constexpr char storage[] = "crosspad";
constexpr char key[] = "buttons-v1";
constexpr uint8_t identity[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};
uint8_t targets[sizeof identity];
bool custom = false;
bool stored = false;

// Guide and Share are separate flags in PadInput. Use two extra bits while
// translating so all buttons can be swapped or merged in a single pass.
constexpr uint32_t guide = 1u << 16, share = 1u << 17;
constexpr uint32_t masks[] = {
    GIP_BTN_A, GIP_BTN_B, GIP_BTN_X, GIP_BTN_Y,
    GIP_BTN_LB, GIP_BTN_RB, GIP_BTN_VIEW, GIP_BTN_MENU, GIP_BTN_L3, GIP_BTN_R3,
    GIP_BTN_DUP, GIP_BTN_DDOWN, GIP_BTN_DLEFT, GIP_BTN_DRIGHT, guide, share, 0
};
static_assert(sizeof masks / sizeof masks[0] == sizeof targets + 1, "disabled target must be last");

bool valid(const uint8_t *map) {
  if (!map) return false;
  for (size_t i = 0; i < sizeof targets; ++i)
    if (map[i] > sizeof targets) return false;
  return true;
}

void selectMap(const uint8_t *map) {
  memmove(targets, map, sizeof targets);
  custom = memcmp(targets, identity, sizeof targets) != 0;
}
}  // namespace

void remap_begin() {
  Preferences prefs;
  uint8_t saved[sizeof targets];
  stored = prefs.begin(storage, true) && prefs.getBytes(key, saved, sizeof saved) == sizeof saved &&
           valid(saved);
  prefs.end();
  selectMap(stored ? saved : identity);
}

const uint8_t *remap_get() { return targets; }

bool remap_save(const uint8_t *map) {
  if (!valid(map)) return false;
  if (stored && memcmp(map, targets, sizeof targets) == 0) return true;
  // putBytes commits the entire profile as one NVS blob. Keep the current
  // mapping if the namespace cannot be opened or the write fails.
  Preferences prefs;
  if (!prefs.begin(storage, false)) return false;
  const bool ok = prefs.putBytes(key, map, sizeof targets) == sizeof targets;
  prefs.end();
  if (!ok) return false;
  selectMap(map);
  stored = true;
  return true;
}

PadInput remap_apply(const PadInput &raw) {
  if (!custom) return raw;
  const uint32_t pressed = raw.buttons | (raw.guide ? guide : 0) | (raw.share ? share : 0);
  uint32_t mapped = raw.buttons & 3u;  // preserve GIP's two non-button bits
  for (size_t i = 0; i < sizeof targets; ++i)
    if (pressed & masks[i]) mapped |= masks[targets[i]];
  PadInput out = raw;
  out.buttons = uint16_t(mapped);
  out.guide = (mapped & guide) != 0;
  out.share = (mapped & share) != 0;
  return out;
}
#endif
