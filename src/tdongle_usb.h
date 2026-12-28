#pragma once
#include "tdongle_controls.h"

namespace tdongle {
// Existing installations can boot from any of the three application slots.
inline Mode savedMode(uint8_t saved, Mode fallback) {
  return saved < outputCount ? static_cast<Mode>(saved) : fallback;
}

// Owned by the gamepad loop. No waits on the radio or USB tasks. A second tap
// while unplugged just changes the target of the pending reconnect.
class UsbChange {
 public:
  enum class Step { Idle, Detach, Attach };
  static constexpr uint32_t detachMs = 300;
  static constexpr uint32_t replyMs = 150;

  explicit UsbChange(Mode mode = Mode::Hid) : target(mode) {}
  Mode target;
  bool busy() const { return state != Running; }
  void request(Mode mode, uint32_t now, bool replyPending) {
    target = mode;
    // Retargeting with BOOT must not shorten a serial acknowledgement.
    if (state == Detached || (state == Queued && !replyPending)) return;
    state = Queued;
    since = now;
    wait = replyPending ? replyMs : 0;
  }
  Step poll(uint32_t now) {
    if (state == Running || now - since < wait) return Step::Idle;
    if (state == Queued) {
      state = Detached;
      since = now;
      wait = detachMs;
      return Step::Detach;
    }
    state = Running;
    return Step::Attach;
  }

 private:
  enum { Running, Queued, Detached } state = Running;
  uint32_t since = 0, wait = 0;
};

Mode outputMode();    // selected profile, including a pending change
bool usbChanging();
void refreshLayout();
bool serialActive();
bool setModes(Input input, Mode output, bool fromSerial);
}  // namespace tdongle
