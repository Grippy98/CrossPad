// SPDX-License-Identifier: Apache-2.0
// Adapted from ghkjgod/PadBridge-S3 (pro2.c, pro2.h), itself adapted from
// PicoSwitch2 by notsosaelin and contributors. See third_party/Switch2/.
// Modified for C++11, wired only, synthetic calibration and a local identity.
#pragma once

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace switch2 {

enum { PRO_RESPONSE = 96, PRO_HOSTS = 2 };
struct pro_hosts_t {
    uint8_t count, address[PRO_HOSTS][6];
};
struct pro_device_t {
    uint8_t info[16], identity[64], factory[352];
    char serial[16];
};
struct pro_session_t {
    uint8_t id, leds, pair_stage, key[16];
    bool imu, registered;
    pro_hosts_t hosts;
    uint32_t count;
};
struct pro_rx_t {
    uint8_t data[256];
    unsigned used, discard;
};
using pro_crypto_t = bool (*)(bool, uint8_t[16], const uint8_t[16], uint8_t[16]);

const uint8_t pro_hid[97] = {
    0x05, 0x01, 0x09, 0x05, 0xA1, 0x01, 0x85, 0x05, 0x05, 0xFF, 0x09, 0x01, 0x15, 0x00,
    0x26, 0xFF, 0x00, 0x95, 0x3F, 0x75, 0x08, 0x81, 0x02, 0x85, 0x09, 0x09, 0x01, 0x95,
    0x02, 0x81, 0x02, 0x05, 0x09, 0x19, 0x01, 0x29, 0x15, 0x25, 0x01, 0x95, 0x15, 0x75,
    0x01, 0x81, 0x02, 0x95, 0x01, 0x75, 0x03, 0x81, 0x03, 0x05, 0x01, 0x09, 0x01, 0xA1,
    0x00, 0x09, 0x30, 0x09, 0x31, 0x09, 0x33, 0x09, 0x35, 0x26, 0xFF, 0x0F, 0x95, 0x04,
    0x75, 0x0C, 0x81, 0x02, 0xC0, 0x05, 0xFF, 0x09, 0x02, 0x26, 0xFF, 0x00, 0x95, 0x34,
    0x75, 0x08, 0x81, 0x02, 0x85, 0x02, 0x09, 0x01, 0x95, 0x3F, 0x91, 0x02, 0xC0,
};
const uint8_t pro_config[80] = {
    0x09, 0x02, (80 & 0xFF), (80 >> 8), 0x02, 0x01, 0x00, 0x80, 0xFA, 0x08, 0x0B, 0x00, 0x01, 0x03,
    0x00, 0x00, 0x00,        0x09,      0x04, 0x00, 0x00, 0x02, 0x03, 0x00, 0x00, 0x00, 0x09, 0x21,
    0x11, 0x01, 0x00,        0x01,      0x22, 0x61, 0x00, 0x07, 0x05, 0x81, 0x03, 0x40, 0x00, 0x01,
    0x07, 0x05, 0x01,        0x03,      0x40, 0x00, 0x01, 0x08, 0x0B, 0x01, 0x01, 0xFF, 0x00, 0x00,
    0x00, 0x09, 0x04,        0x01,      0x00, 0x02, 0xFF, 0x00, 0x00, 0x00, 0x07, 0x05, 0x02, 0x02,
    0x40, 0x00, 0x00,        0x07,      0x05, 0x82, 0x02, 0x40, 0x00, 0x00,
};

static void pack(uint8_t *p, int x, int y) {
    p[0] = x;
    p[1] = (x >> 8) | (y << 4);
    p[2] = y >> 4;
}
inline void pro_device(pro_device_t *d, const uint8_t mac[6]) {
    *d = {};
    const uint8_t profile[] = {2, 1, 4, 0, 0, 0, 12};
    memcpy(d->info, profile, sizeof profile);
    memcpy(d->info + 10, mac, 6);
    snprintf(d->serial, sizeof d->serial, "TD%02X%02X%02X%02X%02X%02X", mac[5], mac[4], mac[3], mac[2],
             mac[1], mac[0]);
    uint8_t *f = d->factory;
    f[0] = 1;
    memcpy(f + 2, d->serial, 14);
    const uint8_t model[] = {0x7e, 5,    0x69, 0x20, 1,    6,    1,    0x20, 0x36, 0x49,
                             0xaa, 0xaa, 0xaa, 0x48, 0xdf, 0xc3, 0x28, 0x28, 0x28};
    memcpy(f + 18, model, sizeof model);
    memset(f + 0x60, 255, 32);
    for (int side = 0; side < 2; side++) {
        uint8_t *cal = f + 0xa8 + 64 * side;
        for (int j = 0; j < 3; j++) {
            int v = j == (side ? 0 : 1) ? 2048 : 1600;
            pack(cal + j * 3, v, v);
        }
    }
    memset(d->identity, 255, 64);
    memcpy(d->identity, f, 0x25);
}
// A bulk packet can contain partial commands or several complete ones.
inline bool pro_feed(pro_rx_t *r, uint8_t b) {
    if (r->discard) {
        r->discard--;
        return false;
    }
    r->data[r->used++] = b;
    if (r->used < 8)
        return false;
    unsigned n = r->data[4] * 256u + r->data[5];
    if (r->data[1] != 0x91 || n > sizeof r->data - 8) {
        r->discard = r->data[1] == 0x91 ? n : 0;
        r->used = 0;
        return false;
    }
    if (r->used != 8 + n)
        return false;
    r->used = 0;
    return true;
}
static unsigned pairing(pro_session_t *s, const pro_device_t *dev, uint8_t sub, const uint8_t *p,
                        size_t n, uint8_t *d, pro_crypto_t crypto) {
    if (sub == 1) {
        s->pair_stage = 0;
        s->registered = false;
        memset(s->key, 0, 16);
        if (n < 2 || !p[1] || p[1] > PRO_HOSTS || n < 2 + 6u * p[1])
            return 0;
        s->hosts = {};
        s->hosts.count = p[1];
        for (unsigned i = 0; i < p[1]; i++) {
            const uint8_t zero[6] = {0};
            if (!memcmp(p + 2 + 6 * i, zero, 6))
                return 0;
            memcpy(s->hosts.address[i], p + 2 + 6 * i, 6);
        }
        s->pair_stage = 1;
        d[0] = 1;
        d[1] = 4;
        d[2] = 1;
        memcpy(d + 3, dev->info + 10, 6);
        return 9;
    }
    // After a power cycle the console can request confirmation before a new
    // exchange. Explicitly report no current session so it can start pairing.
    if (sub == 2 && n >= 17 && s->pair_stage == 1) {
        d[0] = 0;
        return 17;
    }
    if (n >= 17 && crypto && ((sub == 4 && s->pair_stage == 1) || (sub == 2 && s->pair_stage == 2))) {
        if (crypto(sub == 4, s->key, p + 1, d + 1)) {
            s->pair_stage++;
            d[0] = 1;
            return 17;
        }
    }
    if (sub == 3 && s->pair_stage == 3) {
        memset(s->key, 0, sizeof s->key);
        s->pair_stage = 0;
        s->registered = true;
        d[0] = 1;
        return 1;
    }
    return 0;
}
inline unsigned pro_request(pro_session_t *s, const pro_device_t *dev, const uint8_t *c, size_t len,
                     uint8_t out[PRO_RESPONSE], pro_crypto_t crypto) {
    if (len < 8 || c[1] != 0x91 || len != 8u + 256u * c[4] + c[5])
        return 0;
    memset(out, 0, PRO_RESPONSE);
    memcpy(out, c, 4);
    out[1] = 1;
    out[5] = 0xf8;
    uint8_t *d = out + 8, sub = c[3], v = len > 8 ? c[8] : 0;
    unsigned size = 0;
    switch (c[0]) {
    case 3:
        if (sub == 13 || sub == 3) {
            d[0] = 1;
            size = 4;
        }
        if (sub == 10 && (v == 5 || v == 9)) {
            s->id = v;
            s->count = 0;
        }
        break;
    case 2:
        // Only serve virtual calibration data. No access to flash or user settings.
        if (len < 16)
            break;
        if (sub == 4 || sub == 1 || sub == 5) {
            memcpy(d + 4, c + 12, 4);
            size = 8;
            if (sub == 5)
                break;
            unsigned n = sub == 1 ? 64 : v > 80 ? 80 : v;
            uint32_t a;
            memcpy(&a, c + 12, 4);
            d[0] = n;
            size += n;
            for (unsigned j = 0; j < n; j++, a++) {
                uint32_t off = a - 0x13000;
                d[8 + j] = off < sizeof dev->factory ? dev->factory[off] : a == 0x1fa000 ? 0 : 255;
            }
        }
        break;
    case 7:
        size = 1;
        break;
    case 9:
        s->leds = v;
        break;
    case 0x0b:
        if (sub == 3 || sub == 4) {
            size = 4;
            d[0] = sub == 3 ? 0xa5 : 0x34;
            d[1] = sub == 3 ? 14 : 0;
            d[2] = sub == 4 ? 0x83 : 0;
        }
        break;
    case 0x0c:
        if (sub == 1) {
            static const uint8_t masks[] = {1, 2, 4, 128, 16, 32}, values[] = {7, 7, 1, 1, 1, 3};
            for (int i = 0; i < 6; i++)
                if (v & masks[i])
                    d[4 + i] = values[i];
            size = 12;
        } else if (sub == 6) {
            d[4] = len > 12 ? c[12] : 0;
            size = 40;
        } else {
            if (sub == 4)
                s->imu = v != 0;
            size = 4;
        }
        break;
    case 0x10: {
        static const uint8_t fw[] = {2, 1, 4, 2, 12, 0, 0, 0, 0, 2, 3, 0};
        memcpy(d, fw, sizeof fw);
        size = sizeof fw;
        break;
    }
    case 0x11:
        if (sub == 1) {
            d[0] = 3;
            size = 4;
        } else if (sub == 3) {
            // USB device parameters queried just after the calibration reads.
            // PicoSwitch2 switch_pro2.c, r11_03. Field meanings are provisional.
            static const uint8_t parameters[29] = {
                0x01, 0xc0, 0x03, 0x00, 0x00, 0xe7, 0xd0, 0x1c, 0x3b, 0x79,
                0x22, 0xa0, 0x3a, 0x0a, 0xe8, 0x9c, 0x42, 0x58, 0xa0, 0x0b,
                0x42, 0x0a, 0xe8, 0x9c, 0x41, 0x58, 0xa0, 0x0b, 0x41};
            memcpy(d, parameters, sizeof parameters);
            size = sizeof parameters;
        }
        break;
    case 0x15:
        size = pairing(s, dev, sub, c + 8, len - 8, d, crypto);
        if (!size)
            return 0;
        break;
    case 0x16:
        size = 24;
        break;
    case 0x18:
        if (sub == 1) {
            d[2] = 64;
            d[3] = 240;
            d[6] = 96;
            size = 8;
        } else if (sub == 3) {
            d[0] = v;
            size = 1;
        }
        break;
    case 1:
    case 8:
        out[1] = 4;
        break;
    default:
        break;
    }
    return size + 8;
}

}  // namespace switch2
