#pragma once
#include <atomic>
#include <stdint.h>

// USB supplies a desired motor state, while GIP Direct Motor commands have
// a duration. Renew short pulses while active so losing power or a stop frame
// cannot leave a controller vibrating for minutes.
class MotorOutput {
 public:
  static constexpr uint32_t spacingMs = 10, refreshMs = 120, idleMs = 10000;
  static constexpr uint8_t duration = 30;  // 300 ms in GIP units
  static constexpr uint8_t maxRetries = 5;

  // The USB callback and gamepad task can run on different cores. Put the
  // four 0..100 levels into one atomic word, latest complete request wins.
  void request(uint8_t left, uint8_t right, uint8_t lt, uint8_t rt) {
    uint32_t value = level(left) | level(right)<<7 | level(lt)<<14 | level(rt)<<21;
    uint32_t prev = inbox.load();
    while (prev & enabled) {
      if (inbox.compare_exchange_weak(prev, enabled | pending | value)) return;
    }
  }

  // All methods below run on the protocol task only.
  void reset(bool ready, uint32_t now) {
    inbox.store(ready ? enabled : 0);
    target = failures = 0;
    lastSent = now;
    lastRequest = now;
    dirty = stopAgain = false;
  }

  bool active() const { return target != 0; }

  bool waiting() const { return dirty; }

  bool due(uint32_t now) {
    const bool wasDirty = dirty;
    const uint32_t word = inbox.load();
    if (word & pending) {
      const uint32_t latest = inbox.exchange(enabled) & levels;
      if (target != latest || !latest) {
        target = latest;
        dirty = true;
        stopAgain = false;
        failures = 0;
      }
      lastRequest = now;
    }
    if (target && now - lastRequest >= idleMs) {
      target = 0;
      dirty = true;
      stopAgain = false;
      failures = 0;
    }
    if (target && now - lastSent >= refreshMs) dirty = true;
    if (!wasDirty && dirty) queued = now;
    return dirty && now - lastSent >= (stopAgain ? 25u : spacingMs);
  }

  // Prefer the next RX opportunity, but never wait indefinitely for an
  // idle controller. Fall back once per 20 ms even with no inbound traffic.
  bool canSend(uint32_t now, bool awake) const {
    return awake || now - queued >= 20;
  }

  void payload(uint8_t (&out)[9]) const {
    out[0] = 0;
    out[1] = 0x0f;
    out[2] = (target >> 14) & 127;  // LT
    out[3] = (target >> 21) & 127;  // RT
    out[4] = target & 127;          // left grip
    out[5] = (target >> 7) & 127;   // right grip
    out[6] = target ? duration : 0; // zero cancels all motors
    out[7] = out[8] = 0;           // no delay or controller-side repeats
  }

  void submitted(uint32_t now, bool ok) {
    queued = lastSent = now;
    if (!ok && ++failures <= maxRetries) return;
    if (!ok) target = 0;
    // The radio reports queue acceptance only. Repeat a stop once to
    // cover a dropped wireless frame without blocking subsequent effects.
    stopAgain = ok && !target && !stopAgain;
    dirty = stopAgain;
    failures = 0;
  }

 private:
  static uint32_t level(uint8_t n) { return n > 100 ? 100 : n; }
  static constexpr uint32_t enabled = 1u << 31, pending = 1u << 30, levels = (1u << 28) - 1;
  std::atomic<uint32_t> inbox{0};
  uint32_t target = 0, lastSent = 0, lastRequest = 0, queued = 0;
  uint8_t failures = 0;
  bool dirty = false, stopAgain = false;
};
