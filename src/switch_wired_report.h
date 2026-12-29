// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: Copyright (c) 2021 Jason Skuby (mytechtoybox.com)
// SPDX-FileCopyrightText: Copyright (c) 2024 OpenStickCommunity (gp2040-ce.info)
// USB descriptors and button layout adapted from GP2040-CE's
// drivers/switch/SwitchDescriptors.h and SwitchDriver.cpp for CrossPad.
#pragma once

#include "gip.h"

namespace switch_wired {
// Pokkén-style USB HID, one unnumbered report per interface.
constexpr uint8_t device[] = {
    18, 1, 0, 2, 0, 0, 0, 64, 0x0d, 0x0f, 0x92, 0, 0, 1, 1, 2, 0, 1
};
constexpr uint8_t hid[] = {
    0x05, 0x01, 0x09, 0x05, 0xa1, 0x01, // gamepad
    0x15, 0, 0x25, 1, 0x35, 0, 0x45, 1, 0x75, 1, 0x95, 16,
    0x05, 9, 0x19, 1, 0x29, 16, 0x81, 2, // sixteen button bits
    0x05, 1, 0x25, 7, 0x46, 0x3b, 1, 0x75, 4, 0x95, 1, 0x65, 0x14,
    0x09, 0x39, 0x81, 0x42, 0x65, 0, 0x95, 1, 0x81, 1, // hat and padding
    0x26, 0xff, 0, 0x46, 0xff, 0, 0x09, 0x30, 0x09, 0x31, 0x09, 0x32,
    0x09, 0x35, 0x75, 8, 0x95, 4, 0x81, 2, // X, Y, Z, Rz
    0x06, 0, 0xff, 0x09, 0x20, 0x95, 1, 0x81, 2, // vendor byte
    0x0a, 0x21, 0x26, 0x95, 8, 0x91, 2, 0xc0 // eight-byte OUT report
};
struct Interface {
    uint8_t descriptor[9], report[9], out[7], in[7];
};
constexpr Interface gamepad(uint8_t number, uint8_t out, uint8_t in) {
    return {{9, 4, number, 0, 2, 3, 0, 0, 0},
            {9, 0x21, 0x11, 1, 0, 1, 0x22, sizeof hid, 0},
            {7, 5, out, 3, 64, 0, 1},
            {7, 5, in, 3, 64, 0, 1}};
}
template<int N> struct Configuration {
    uint8_t header[9];
    Interface pads[N];
};
constexpr Configuration<1> config = {
    {9, 2, sizeof config, 0, 1, 1, 0, 0x80, 250},
    {gamepad(0, 0x02, 0x81)}
};
constexpr Configuration<2> dualConfig = {
    {9, 2, sizeof dualConfig, 0, 2, 1, 0, 0x80, 250},
    {gamepad(0, 0x02, 0x81), gamepad(1, 0x04, 0x83)}
};
static_assert(sizeof config == 41 && sizeof dualConfig == 73, "Switch descriptor layout");

// Keep the current player if another pad takes a lower slot.
inline int selectSlot(int current, const Pad &(*at)(int), int other = -1) {
    if (current >= 0 && current < MAX_PADS && at(current).stage == PAD_READY) return current;
    for (int i = 0; i < MAX_PADS; ++i)
        if (i != other && at(i).stage == PAD_READY) return i;
    return -1;
}

inline uint8_t hat(uint16_t buttons) {
    switch (buttons & (GIP_BTN_DUP | GIP_BTN_DDOWN | GIP_BTN_DLEFT | GIP_BTN_DRIGHT)) {
        case GIP_BTN_DUP:                      return 0;
        case GIP_BTN_DUP | GIP_BTN_DRIGHT:     return 1;
        case GIP_BTN_DRIGHT:                   return 2;
        case GIP_BTN_DDOWN | GIP_BTN_DRIGHT:   return 3;
        case GIP_BTN_DDOWN:                    return 4;
        case GIP_BTN_DDOWN | GIP_BTN_DLEFT:    return 5;
        case GIP_BTN_DLEFT:                    return 6;
        case GIP_BTN_DUP | GIP_BTN_DLEFT:      return 7;
        default:                               return 8; // also neutral for opposing directions
    }
}

// Both PadInput and Switch wired HID use down-positive Y.
inline uint8_t axis(int16_t value) { return uint8_t((int32_t(value) + 32768) >> 8); }

struct Report {
    uint8_t buttons, system, hat, lx, ly, rx, ry, vendor;
};
static_assert(sizeof(Report) == 8, "Switch wired report length");

inline Report input(const PadInput &p) {
    const uint16_t b = p.buttons;
    // Preserve face positions. Switch bit order is Y, B, A, X, L, R, ZL, ZR.
    // Match the Switch 2 profile's quarter-press digital trigger threshold.
    const uint8_t buttons = (b & GIP_BTN_X ? 1 : 0) | (b & GIP_BTN_A ? 2 : 0) |
                            (b & GIP_BTN_B ? 4 : 0) | (b & GIP_BTN_Y ? 8 : 0) |
                            (b & GIP_BTN_LB ? 16 : 0) | (b & GIP_BTN_RB ? 32 : 0) |
                            (p.lt >= 256 ? 64 : 0) | (p.rt >= 256 ? 128 : 0);
    const uint8_t system = (b & GIP_BTN_VIEW ? 1 : 0) | (b & GIP_BTN_MENU ? 2 : 0) |
                           (b & GIP_BTN_L3 ? 4 : 0) | (b & GIP_BTN_R3 ? 8 : 0) |
                           (p.guide ? 16 : 0) | (p.share ? 32 : 0);
    return {buttons, system, hat(b), axis(p.lx), axis(p.ly), axis(p.rx), axis(p.ry), 0};
}
}  // namespace switch_wired
