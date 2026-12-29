#pragma once
#include <stdint.h>

namespace tdongle {
// Values are also stored in NVS and used by the serial protocol.
enum class Input : uint8_t { Xbox = 0, Mixed = 1, Ble = 2 };

inline Input nextInput(Input input) {
  switch (input) {
    case Input::Mixed: return Input::Xbox;
    case Input::Xbox:  return Input::Ble;
    default:           return Input::Mixed;
  }
}

inline const char *inputName(Input input) {
  switch (input) {
    case Input::Mixed: return "Mixed";
    case Input::Xbox:  return "Xbox only";
    default:           return "BLE only";
  }
}

enum class Mode : uint8_t { Hid, XInput, Switch2, Switch, SwitchDual };
constexpr uint8_t outputCount = static_cast<uint8_t>(Mode::SwitchDual) + 1;

inline Mode nextMode(Mode mode) {
  switch (mode) {
    case Mode::Hid:    return Mode::XInput;
    case Mode::XInput: return Mode::Switch2;
    case Mode::Switch2: return Mode::Switch;
    case Mode::Switch: return Mode::SwitchDual;
    default:           return Mode::Hid;
  }
}

inline const char *modeName(Mode mode) {
  switch (mode) {
    case Mode::Hid:    return "USB HID";
    case Mode::XInput: return "XINPUT";
    case Mode::Switch2: return "SWITCH 2 PRO";
    case Mode::SwitchDual: return "SWITCH DUAL";
    default:           return "SWITCH";
  }
}

enum class Action { None, Wake, SwitchMode, Pair, SwitchInput };

// GPIO0 serves several purposes. Decide the gesture only on a stable release.
// A deliberate gap between tap and hold prevents a slow tap from changing
// modes while trying to pair. The separate boot guard handles a 10 s hold.
class Controls {
 public:
  static constexpr uint32_t sleepMs = 30000;
  static constexpr uint32_t tapMs = 600;
  static constexpr uint32_t holdMs = 1500;
  static constexpr uint32_t inputMs = 5000;
  static constexpr uint32_t warningMs = 8000;
  static constexpr uint32_t bootMs = 10000;
  explicit Controls(uint32_t now = 0) : lastUse(now) {}

  Action update(uint32_t now, bool pressed) {
    if (pressed != raw) {
      raw = pressed;
      edge = now;
    }
    // Latch off until BOOT is pressed, even when the uptime counter rolls over.
    if (!down && now - lastUse >= sleepMs) lit = false;
    if (raw == down || now - edge < 25) return Action::None;
    down = raw;
    if (down) {
      started = edge;
      wakeOnly = !lit;
      lit = true;
      return wakeOnly ? Action::Wake : Action::None;
    }
    lastUse = now;
    uint32_t duration = edge - started;
    if (duration >= warningMs) return Action::None;
    if (duration >= inputMs) return Action::SwitchInput;
    if (duration >= holdMs) return Action::Pair;
    if (!wakeOnly && duration < tapMs) return Action::SwitchMode;
    return Action::None;
  }

  bool awake() const { return lit; }
  uint32_t held(uint32_t now) const { return down ? (raw ? now : edge) - started : 0; }

 private:
  uint32_t lastUse, edge = 0, started = 0;
  bool raw = false, down = false, lit = true, wakeOnly = false;
};
}  // namespace tdongle
