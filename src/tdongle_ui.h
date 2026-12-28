#pragma once
#include "tdongle_controls.h"
#include <Adafruit_GFX.h>

namespace tdongle {
enum class DisplayState { Normal, Pairing, Holding, Switching, Error, SwitchingInput };
struct Reading {
  int8_t rssi;     // dBm, zero when unavailable
  int8_t battery;  // 0..3, -1 when not reported
  uint8_t player;  // USB pad number, zero if there is no USB slot
  uint16_t rate;   // wireless input reports in the last sample interval
  uint16_t pid;    // identifies Switch 2 controller models
  bool rumbling;   // a motor effect has been requested
};

struct Display {
  bool awake, mounted, suspended, connecting;
  Mode mode;
  DisplayState state;
  uint8_t count, known, channel, pairSeconds, page;
  uint32_t heldMs;
  Reading rows[2];
  Input input;     // wireless input, independent of USB output
  bool bleError;   // BLE unavailable, Xbox Wireless still usable in Mixed
};

inline const char *controllerName(uint16_t pid) {
  switch (pid) {
    case 0x2066: return "Joy-Con R";
    case 0x2067: return "Joy-Con L";
    case 0x2069: return "Pro";
    default:     return "Xbox";
  }
}

// All drawing uses the same 160 x 80 canvas on the ESP and in the host tests.
inline void draw(Adafruit_GFX &g, const Display &s) {
  const uint16_t bg = 0x0862, panel = 0x1124, white = 0xF7DF, grey = 0xA539;
  const uint16_t green = 0x57F4, cyan = 0x469F, amber = 0xFDC8, red = 0xF34B;
  auto text = [&](int x, int y, const char *str, uint16_t color, int scale = 1) {
    g.setCursor(x, y);
    g.setTextSize(scale);
    g.setTextColor(color);
    g.print(str);
  };
  g.setTextWrap(false);
  g.fillScreen(bg);
  if (!s.awake) return;
  char buf[32];
  g.fillRect(0, 0, 160, 16, panel);
  text(5, 4, "OUT", cyan);
  text(29, 4, modeName(s.mode), white);
  const char *usb = s.suspended ? "SLEEP" : s.mounted ? "USB OK" : "NO USB";
  const uint16_t color = s.suspended ? cyan : s.mounted ? green : amber;
  g.fillCircle(111, 7, 2, color);
  text(119, 4, usb, color);
  g.drawFastHLine(5, 65, 150, panel);

  if (s.state == DisplayState::Switching || s.state == DisplayState::SwitchingInput) {
    bool input = s.state == DisplayState::SwitchingInput;
    text(5, 23, input ? "CHANGING INPUT TO" : "CHANGING USB OUTPUT TO", grey);
    const char *target = input ? inputName(s.input) : modeName(s.mode);
    text((160 - 12 * strlen(target)) / 2, 39, target, cyan, 2);
    const char *detail = s.input == Input::Mixed ? "Xbox + Switch 2 BLE" :
                         s.input == Input::Ble ? "Switch 2 BLE only" : "Xbox Wireless only";
    text(5, 70, input ? detail : "USB will reconnect", grey);
    return;
  }
  if (s.state == DisplayState::Error) {
    text(5, 23, "Mode unavailable", red);
    text(5, 39, "Restart and try again", white);
    text(5, 70, "Current mode kept", grey);
    return;
  }
  if (s.state == DisplayState::Holding) {
    bool boot = s.heldMs >= Controls::warningMs;
    bool input = s.heldMs >= Controls::inputMs;
    bool ready = s.heldMs >= Controls::holdMs;
    uint16_t accent = boot ? red : input ? amber : cyan;
    uint32_t start = boot ? Controls::warningMs : input ? Controls::inputMs : ready ? Controls::holdMs : 0;
    uint32_t end = boot ? Controls::bootMs : input ? Controls::warningMs : ready ? Controls::inputMs : Controls::holdMs;
    if (boot) text(5, 22, "BOOTLOADER AT 10s", accent);
    else if (input) {
      snprintf(buf, sizeof(buf), "INPUT TO %s", inputName(nextInput(s.input)));
      text(5, 22, buf, accent);
    } else {
      text(5, 22, s.pairSeconds ? "CANCEL PAIRING" : "PAIR CONTROLLER", accent);
    }
    int progress = s.heldMs >= end ? 150 : 150 * (s.heldMs - start) / (end - start);
    g.fillRect(5, 39, 150, 5, panel);
    if (progress) g.fillRect(5, 39, progress, 5, accent);
    text(5, 52, boot ? "Release to cancel" : ready ? "Release now" : "Keep holding...", white);
    text(5, 70, boot ? "Hold for USB downloader" : input ? "Release before 8s" :
         ready ? "Hold 5s to change input" : "Hold 1.5s then release", grey);
    return;
  }

  const bool bleOnly = s.input == Input::Ble;
  const bool showModel = s.input != Input::Xbox;
  const bool bleOff = showModel && s.bleError;
  text(5, 21, "IN", cyan);
  text(29, 21, bleOnly ? "BLE ONLY" : showModel ? "MIXED" : "XBOX", s.count ? green : white);
  if (bleOnly && bleOff) {
    text(5, 37, "BLE unavailable", red);
    text(5, 51, "Restart and try again", white);
    text(5, 70, "Hold 5s to change input", grey);
    return;
  }
  if (bleOff) text(62, 21, "BLE OFF", amber);
  if (s.state == DisplayState::Pairing) {
    snprintf(buf, sizeof(buf), "PAIR %us", s.pairSeconds);
    text(107, 21, buf, cyan);
    if (bleOnly) {
      text(5, 38, "Hold SYNC on controller", white);
      text(5, 51, "until lights flash", white);
    } else if (s.input == Input::Mixed && !bleOff) {
      text(5, 38, "Xbox", green);
      text(66, 38, "Hold Pair", white);
      text(5, 51, "Switch 2", cyan);
      text(66, 51, "Hold SYNC", white);
    } else {
      text(5, 38, "Hold Xbox Pair button", white);
      text(5, 51, "until light flashes", white);
    }
    text(5, 70, "Hold BOOT 1.5s to cancel", cyan);
    return;
  }
  if (!bleOff) {
    snprintf(buf, sizeof(buf), "%u PAD%s", s.count, s.count == 1 ? "" : "S");
    text(bleOnly ? 86 : 73, 21, buf, grey);
  }
  if (s.count > 2) snprintf(buf, sizeof(buf), "%u/%u", s.page + 1, (s.count + 1) / 2);
  else if (bleOff) snprintf(buf, sizeof(buf), "%u PAD%s", s.count, s.count == 1 ? "" : "S");
  else if (!bleOnly) snprintf(buf, sizeof(buf), "CH %u", s.channel);
  else buf[0] = '\0';
  if (buf[0]) text(154 - 6 * strlen(buf), 21, buf, grey);
  if (!s.count) {
    text(5, 37, "CrossPad", white, 2);
    snprintf(buf, sizeof(buf), "%s / %u saved", s.connecting ? "Linking" : "Waiting", s.known);
    text(5, 55, buf, grey);
  }
  for (int i = 0; i < 2 && 2 * s.page + i < s.count; ++i) {
    int y = 36 + 16 * i;
    const Reading &r = s.rows[i];
    snprintf(buf, sizeof(buf), "P%u", r.player);
    text(5, y, r.player ? buf : "--", r.player && !r.rumbling ? green : amber);
    if (showModel) text(23, y, controllerName(r.pid), white);
    snprintf(buf, sizeof(buf), showModel ? "%3uHz" : "%3u Hz", r.rate);
    text(showModel ? 80 : 23, y, buf, showModel ? grey : white);
    int x = showModel ? 119 : 68;
    if (r.rssi) {
      int bars = r.rssi > -55 ? 4 : r.rssi > -68 ? 3 : r.rssi > -78 ? 2 : 1;
      for (int b = 0; b < 4; b++)
        g.fillRect(x + 3*b, y+5-2*b, 2, 3+2*b, b < bars ? cyan : panel);
      if (!showModel) {
        snprintf(buf, sizeof(buf), "%d dBm", r.rssi);
        text(84, y, buf, grey);
      }
    } else {
      g.drawFastHLine(x + 2, y + 4, 7, grey);
    }
    g.drawRect(137, y, 16, 8, grey);
    g.fillRect(153, y+2, 2, 4, grey);
    if (r.battery < 0) g.drawFastHLine(142, y+4, 6, grey);
    else g.fillRect(139, y+2, (r.battery+1)*3, 4, r.battery ? green : red);
  }
  text(3, 70, "Tap USB", cyan);
  text(50, 70, "1.5s Pair", grey);
  text(109, 70, "5s Input", cyan);
}
}  // namespace tdongle
