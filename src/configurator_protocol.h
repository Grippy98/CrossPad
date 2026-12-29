#pragma once
#include <stdint.h>
#include "gip.h"
#include "tdongle_controls.h"

namespace configwire {
// '@' through LF belongs entirely to the configurator. In particular, an
// invalid, truncated or oversized packet must never execute console shortcuts.
class Frame {
  char bytes[18];
  uint8_t size = 0;
  bool active = false, invalid = false, cr = false;
 public:
  template<class Handler>
  bool feed(char c, Handler handler) {
    if (!active) {
      if (c != '@') return false;
      active = true;
      size = 0;
      invalid = cr = false;
    } else if (c == '\n') {
      active = false;
      handler(bytes, invalid ? 0 : size);
    } else if (c == '\r' && !cr) cr = true;
    else if (size >= sizeof(bytes) || cr || c < ' ' || c > '~') invalid = true;
    else bytes[size++] = c;
    return true;
  }
};

struct Command {
  char op;
  uint8_t slot, value, map[16];
  bool parse(const char *data, uint8_t n) {
    if (!n) return false;
    op = data[0];
    switch (op) {
      case 'H': case 'C': return n == 1;
      case 'M':
        if (n != 17) return false;
        for (int i = 0; i < 16; ++i) {
          if (data[i+1] < 'A' || data[i+1] > 'Q') return false;
          map[i] = data[i+1] - 'A';
        }
        return true;
      case 'P': case 'S':
        if (n != (op == 'P' ? 2 : 3) || data[1] < '0' || data[1] > (op == 'P' ? '1' : '2')) return false;
        value = data[1] - '0';
        if (op == 'P') return true;
        slot = data[2] - '0';  // USB profile
        return slot < tdongle::outputCount;
      case 'T': case 'V':
        if (n != (op == 'T' ? 2 : 3)) return false;
        slot = data[1] - '1';
        if (slot >= MAX_PADS) return false;
        if (op == 'T') return true;
        value = data[2] - '0';
        return value < 4;
      default: return false;
    }
  }
};

inline uint16_t buttons(const PadInput &p) {
  // Must match the remap table, including Guide and Share.
  return ((p.buttons >> 4) & 15) | ((p.buttons >> 8) & 48)
       | ((p.buttons & GIP_BTN_VIEW) ? 64 : 0) | ((p.buttons & GIP_BTN_MENU) ? 128 : 0)
       | ((p.buttons >> 6) & 0x300) | ((p.buttons & 0xf00) << 2)
       | (p.guide ? 0x4000 : 0) | (p.share ? 0x8000 : 0);
}

inline int upPositive(int16_t y) { return y == -32768 ? 32767 : -int(y); }
}
