// Run with python3 tools/test_switch2.py. No board or USB connection needed.
#include <cassert>
#include <cstdio>
#include "switch2_report.h"

using namespace switch2;

static Pad pads[MAX_PADS] = {};
static const Pad &at(int i) { return pads[i]; }
static unsigned x(const uint8_t *v) { return v[0] | ((v[1] & 15u) << 8); }
static unsigned y(const uint8_t *v) { return (v[1] >> 4) | (v[2] << 4); }

static void ownership() {
    assert(selectSlot(-1, at) == -1);
    pads[3].stage = PAD_READY;
    assert(selectSlot(-1, at) == 3);
    pads[1].stage = PAD_READY;
    assert(selectSlot(3, at) == 3);
    pads[3].stage = PAD_FREE;
    assert(selectSlot(3, at) == 1);
    pads[1].stage = PAD_ASSOC;
    assert(selectSlot(1, at) == -1);
}

static void reports() {
    Pad p{};
    p.stage = PAD_READY;
    uint8_t r[63];
    input(9, 0x101, nullptr, r);
    assert(r[0] == 1 && r[1] == 0x25 && !r[2] && !r[3] && !r[4]);
    assert(x(r+5) == 2048 && y(r+5) == 2048 && x(r+8) == 2048 && y(r+8) == 2048);
    assert(r[11] == 0x30);
    for (unsigned i = 12; i < sizeof r; ++i) assert(!r[i]);

    struct Mapping { uint16_t mask; unsigned bit9, bit5; };
    const Mapping cases[] = {
        {GIP_BTN_A,0,2}, {GIP_BTN_B,1,3}, {GIP_BTN_X,2,0}, {GIP_BTN_Y,3,1},
        {GIP_BTN_MENU,6,9}, {GIP_BTN_VIEW,14,8}, {GIP_BTN_L3,15,11}, {GIP_BTN_R3,7,10},
        {GIP_BTN_LB,12,22}, {GIP_BTN_RB,4,6}, {GIP_BTN_DUP,11,17}, {GIP_BTN_DDOWN,8,16},
        {GIP_BTN_DLEFT,10,19}, {GIP_BTN_DRIGHT,9,18}
    };
    for (const auto &c : cases) {
        p.in.buttons = c.mask;
        input(9, 0, &p, r);
        assert((r[2] | r[3] << 8 | r[4] << 16) == (1 << c.bit9));
        input(5, 0, &p, r);
        assert((r[4] | r[5] << 8 | r[6] << 16) == (1 << c.bit5) && !r[7]);
    }

    p.in.buttons = GIP_BTN_DUP | GIP_BTN_DRIGHT;
    p.in.guide = p.in.share = true;
    p.in.lt = 255;
    p.in.rt = 256;
    p.in.lx = p.in.ly = -32768;
    p.in.rx = p.in.ry = 32767;
    input(9, 3, &p, r);
    assert(r[2] == 0x20 && r[3] == 0x0a && r[4] == 3);
    assert(x(r+5) == 448 && y(r+5) == 3648 && x(r+8) == 3648 && y(r+8) == 448);
    p.in.lt = 1023;
    p.in.rt = 0;
    input(5, 0x12345678, &p, r);
    assert(r[0] == 0x78 && r[3] == 0x12 && r[4] == 0 && r[5] == 0x30 && r[6] == 0x86);
    assert(x(r+10) == 448 && y(r+10) == 3648 && x(r+13) == 3648 && y(r+13) == 448);
    // A released slot may still contain old state until it is reused.
    p.stage = PAD_FREE;
    input(9, 0, &p, r);
    assert(!r[2] && !r[3] && !r[4] && x(r+5) == 2048 && y(r+8) == 2048);
}

static void usb() {
    assert(sizeof pro_hid == 97 && pro_config[2] == sizeof pro_config && pro_config[4] == 2);
    unsigned endpoints = 0, desc = 0;
    while (desc < sizeof pro_config) {
        const auto *d = pro_config + desc;
        assert(d[0] >= 2 && desc + d[0] <= sizeof pro_config);
        if (d[1] == 0x21) assert(d[7] == sizeof pro_hid);
        if (d[1] == 5) {
            const uint8_t addresses[] = {0x81, 1, 2, 0x82};
            assert(endpoints < 4 && d[2] == addresses[endpoints]);
            assert(d[3] == (endpoints < 2 ? 3 : 2) && d[4] == 64);
            ++endpoints;
        }
        desc += d[0];
    }
    assert(desc == sizeof pro_config && endpoints == 4);

    pro_rx_t rx{};
    pro_device_t device{};
    pro_session_t session{};
    const uint8_t id[] = {1,2,3,4,5,6};
    pro_device(&device, id);
    assert(!memcmp(device.info + 10, id, sizeof id));
    assert(!strcmp(device.serial, "TD060504030201"));
    assert(x(device.factory + 0xa8) == 1600 && y(device.factory + 0xab) == 2048);
    assert(x(device.factory + 0xe8) == 2048 && y(device.factory + 0xeb) == 1600);

    // An initialization event followed by a format choice and an 80-byte
    // calibration read. Interleave byte-by-byte delivery as on the USB FIFO.
    const uint8_t stream[] = {
        3,0x91,0,13,0,0,0,0,
        3,0x91,0,10,0,4,0,0,9,0,0,0,
        2,0x91,0,4,0,8,0,0,80,0,0,0,0,0x30,1,0
    };
    uint8_t reply[PRO_RESPONSE];
    unsigned complete = 0;
    for (uint8_t byte : stream) {
        size_t n = rx.used + 1;
        if (!pro_feed(&rx, byte)) continue;
        unsigned len = pro_request(&session, &device, rx.data, n, reply, nullptr);
        if (complete == 0) assert(len == 12 && reply[8] == 1);
        if (complete == 1) assert(len == 8 && session.id == 9);
        if (complete == 2) assert(len == 96 && !memcmp(reply + 16, device.factory, 80));
        ++complete;
    }
    assert(complete == 3 && rx.used == 0);
}

int main() {
    ownership();
    reports();
    usb();
    puts("Switch 2 slot selection, buttons, triggers, axes, neutral state, descriptors and USB commands passed.");
}
