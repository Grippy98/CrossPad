// SPDX-License-Identifier: Apache-2.0
// Switch 2 report layout adapted from PadBridge-S3 and PicoSwitch2.
// Xbox mapping and 16-bit axis conversion added here. See third_party/Switch2/.
#pragma once

#include "gip.h"
#include "switch2/pro2.h"

namespace switch2 {

// Keep the first ready pad until it disconnects, even when another pad
// subsequently occupies an earlier radio slot.
inline int selectSlot(int current, const Pad &(*at)(int)) {
    if (current >= 0 && current < MAX_PADS && at(current).stage == PAD_READY) return current;
    for (int i = 0; i < MAX_PADS; ++i)
        if (at(i).stage == PAD_READY) return i;
    return -1;
}

// Match the synthetic calibration in pro_device(). PadInput uses down-positive
// Y, whereas both Nintendo reports use up-positive Y.
inline uint16_t axis(int16_t v, bool invert = false) {
    int32_t scaled = int32_t(v) * 1600;
    int32_t delta = (scaled + (scaled < 0 ? -16384 : 16384)) / 32768;
    return uint16_t(2048 + (invert ? -delta : delta));
}

inline void input(uint8_t id, uint32_t tick, const Pad *pad, uint8_t out[63]) {
    memset(out, 0, 63);
    const bool active = pad && pad->stage == PAD_READY;
    const PadInput p = active ? pad->in : PadInput{};
    const bool pc = id == 5;
    uint8_t *b = out + (pc ? 4 : 2);
    uint8_t *sticks = out + (pc ? 10 : 5);
    pack(sticks,     axis(p.lx), axis(p.ly, true));
    pack(sticks + 3, axis(p.rx), axis(p.ry, true));

    // Preserve button positions. South/east/west/north are B/A/Y/X on Switch.
    // The Switch has digital ZL/ZR. Require a quarter press on LT/RT.
    const uint16_t m = p.buttons;
    const bool pressed[] = {
        bool(m & GIP_BTN_A),  bool(m & GIP_BTN_B),   bool(m & GIP_BTN_X),    bool(m & GIP_BTN_Y),
        bool(m & GIP_BTN_RB), p.rt >= 256,           bool(m & GIP_BTN_MENU), bool(m & GIP_BTN_R3),
        bool(m & GIP_BTN_DDOWN), bool(m & GIP_BTN_DRIGHT), bool(m & GIP_BTN_DLEFT), bool(m & GIP_BTN_DUP),
        bool(m & GIP_BTN_LB), p.lt >= 256,           bool(m & GIP_BTN_VIEW), bool(m & GIP_BTN_L3),
        p.guide, p.share
    };
    // Report 9 (console) is already in the order above. Report 5 uses
    // the alternate button bit positions requested by some desktop hosts.
    static const uint8_t bits5[] = {2,3,0,1,6,7,9,10,16,18,19,17,22,23,8,11,12,13};
    static_assert(sizeof bits5 == sizeof pressed / sizeof pressed[0], "button map");
    for (size_t n = 0; n < sizeof bits5; ++n) {
        if (!pressed[n]) continue;
        const uint8_t bit = pc ? bits5[n] : n;
        b[bit / 8] |= uint8_t(1u << (bit % 8));
    }
    if (pc) {
        memcpy(out, &tick, 4); // little-endian on ESP32-S3
        out[31] = 0xa0;
        out[32] = 15;
        out[33] = 32;
        out[41] = 1;
    } else {
        out[0] = uint8_t(tick);
        // Four Xbox battery bands, external power for the wired bridge.
        out[1] = active && pad->battKnown && pad->battType == 1
            ? uint8_t(1 | ((pad->battLevel & 3) * 3 << 2)) : 0x25;
        out[11] = 0x30;
    }
}

}  // namespace switch2
