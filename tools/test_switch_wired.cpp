// Exercise the actual wired profile using the host-side TinyUSB shim.
#include "remap.h"
#include "switch_wired_report.h"
#include "usb_profiles.h"
#include <cassert>
#include <cstdio>

using namespace switch_wired;
using namespace usbWired;
static Pad pads[MAX_PADS]{};
static bool ready[2], accept[2];
static Report sent[2];
static unsigned transfers[2];

const Pad &gip_pad(int slot) {
    assert(slot >= 0 && slot < MAX_PADS);
    return pads[slot];
}
PadInput remap_apply(const PadInput &raw) {
    PadInput mapped = raw;
    if (raw.buttons == GIP_BTN_A) mapped.buttons = GIP_BTN_Y;
    return mapped;
}

bool tud_hid_n_ready(uint8_t instance) {
    assert(instance < hid_slots() && instance < 2);
    return ready[instance];
}
bool tud_hid_n_report(uint8_t instance, uint8_t id, const void *data, uint16_t size) {
    assert(tud_hid_n_ready(instance) && id == 0 && size == sizeof(Report));
    if (!accept[instance]) return false;
    memcpy(&sent[instance], data, size);
    ++transfers[instance];
    return true;
}

static void descriptors() {
    const auto *dev = deviceDescriptor();
    assert(dev[0] == 18 && dev[7] == 64 && dev[8] == 0x0d && dev[9] == 0x0f);
    assert(dev[10] == 0x92 && !dev[11] && !dev[16] && dev[17] == 1);
    assert(stringDescriptor(0, 0)[1] == 0x0409 && !stringDescriptor(3, 0));
    const auto *product = stringDescriptor(2, 0x0409);
    assert(product[0] == 0x0324 && product[1] == 'P' && product[17] == 'R');
    const auto *cfg = configurationDescriptor();
    assert(cfg[2] == sizeof config && cfg[4] == 1 && cfg[13] == 2 && cfg[14] == 3);
    assert(cfg[19] == 0x21 && cfg[24] == 0x22 && cfg[25] == sizeof hid && !cfg[26]);
    assert(cfg[29] == 2 && cfg[36] == 0x81);
    assert(cfg[31] == 64 && cfg[33] == 1 && cfg[38] == 64 && cfg[40] == 1);
    // Count the actual report bits declared in the HID short items.
    const auto *desc = reportDescriptor();
    int bits = 0, count = 0, in = 0, out = 0;
    for (size_t i = 0; i < sizeof hid;) {
        const uint8_t tag = desc[i++];
        const unsigned len = tag & 3;
        assert(tag != 0x85 && len < 3 && i + len <= sizeof hid);
        if (tag == 0x75) bits = desc[i];
        if (tag == 0x95) count = desc[i];
        if (tag == 0x81) in += bits * count;
        if (tag == 0x91) out += bits * count;
        i += len;
    }
    assert(in == 64 && out == 64);

    dual_begin();
    const auto *dual = configurationDescriptor();
    assert(dual[2] == sizeof dualConfig && !dual[3] && dual[4] == 2);
    assert(!memcmp(dual + 9, cfg + 9, 32)); // Same first interface in both modes.
    const auto *second = dual + 41;
    assert(second[2] == 1 && second[20] == 0x04 && second[27] == 0x83);
    for (int i = 0; i < 32; ++i)
        if (i != 2 && i != 20 && i != 27) assert(second[i] == cfg[9+i]);
    assert(reportDescriptor() == desc);
    hid_begin();
    assert(configurationDescriptor() == cfg);
}

static void mappings() {
    const uint16_t masks[] = {GIP_BTN_X, GIP_BTN_A, GIP_BTN_B, GIP_BTN_Y,
                              GIP_BTN_LB, GIP_BTN_RB, 0, 0, GIP_BTN_VIEW, GIP_BTN_MENU,
                              GIP_BTN_L3, GIP_BTN_R3, 0, 0};
    for (int i = 0; i < 14; ++i) {
        PadInput p{};
        p.buttons = masks[i];
        p.lt = i == 6 ? 256 : 255;
        p.rt = i == 7 ? 256 : 255;
        p.guide = i == 12;
        p.share = i == 13;
        const auto r = input(p);
        assert((r.buttons | (r.system << 8)) == (1 << i) && r.hat == 8 && !r.vendor);
    }
    const uint16_t directions[] = {
        GIP_BTN_DUP, GIP_BTN_DUP | GIP_BTN_DRIGHT, GIP_BTN_DRIGHT, GIP_BTN_DDOWN | GIP_BTN_DRIGHT,
        GIP_BTN_DDOWN, GIP_BTN_DDOWN | GIP_BTN_DLEFT, GIP_BTN_DLEFT, GIP_BTN_DUP | GIP_BTN_DLEFT, 0
    };
    for (int i = 0; i <= 8; ++i) assert(hat(directions[i] | GIP_BTN_A) == i);
    assert(hat(GIP_BTN_DUP | GIP_BTN_DDOWN) == 8 && hat(GIP_BTN_DLEFT | GIP_BTN_DRIGHT) == 8);
    PadInput p{};
    p.lx = -16384; p.ly = -32768; p.rx = 16384; p.ry = 32767;
    p.lt = p.rt = 1023;
    const auto r = input(p);
    assert(r.lx == 64 && r.ly == 0 && r.rx == 192 && r.ry == 255 && r.buttons == 0xc0);
}

static void lifetime() {
    const uint8_t neutral[] = {0,0,8,128,128,128,128,0};
    uint8_t bytes[9]{};
    hid_begin();
    assert(hid_slots() == 1 && hid_pad_slot(0) == -1 && hid_pad_slot(1) == -1);
    assert(getReport(0, 0, HID_REPORT_TYPE_INPUT, bytes, sizeof bytes) == 8);
    assert(!memcmp(bytes, neutral, 8));
    assert(!getReport(1, 0, HID_REPORT_TYPE_INPUT, bytes, 8));
    assert(!getReport(0, 1, HID_REPORT_TYPE_INPUT, bytes, 8));
    assert(!getReport(0, 0, HID_REPORT_TYPE_OUTPUT, bytes, 8));
    pads[3].stage = PAD_READY;
    pads[3].in.buttons = GIP_BTN_A;
    hid_task();
    assert(hid_pad_slot(0) == 3 && !hid_reports_sent());
    bytes[1] = 0xaa;
    assert(getReport(0, 0, HID_REPORT_TYPE_INPUT, bytes, 1) == 1);
    assert(bytes[0] == 8 && bytes[1] == 0xaa && pads[3].in.buttons == GIP_BTN_A);
    pads[1].stage = PAD_READY;
    pads[1].in.guide = true;
    ready[0] = true;
    hid_task();
    assert(!hid_reports_sent());
    accept[0] = true;
    hid_task();
    assert(hid_reports_sent() == 1 && sent[0].buttons == 8 && hid_pad_slot(0) == 3);
    pads[3].stage = PAD_FREE;
    hid_task();
    assert(hid_pad_slot(0) == 1 && sent[0].system == 16 && !sent[0].buttons);
    pads[1].stage = PAD_ASSOC;
    hid_task();
    assert(hid_pad_slot(0) == -1 && !memcmp(&sent[0], neutral, 8));
    setReport(0, HID_REPORT_TYPE_OUTPUT, bytes, 8);
    assert(!hid_rumble_msgs());
    hid_begin();
    assert(!hid_reports_sent());
}

static void dual() {
    for (auto &pad : pads) pad = {};
    const Report neutral = input({});
    transfers[0] = transfers[1] = 0;
    ready[0] = ready[1] = accept[0] = accept[1] = true;
    pads[6].stage = PAD_READY;
    pads[6].in.buttons = GIP_BTN_A;
    dual_begin();
    assert(hid_slots() == 2 && hid_pad_slot(0) == 6 && hid_pad_slot(1) == -1);
    assert(hid_pad_slot(-1) == -1 && hid_pad_slot(2) == -1);
    hid_task();
    assert(sent[0].buttons == 8 && !memcmp(&sent[1], &neutral, sizeof neutral));
    pads[2].stage = PAD_READY;
    pads[2].nintendo = true;
    pads[2].in.buttons = GIP_BTN_B;
    pads[2].in.lx = 32767;
    hid_task();
    assert(hid_pad_slot(0) == 6 && hid_pad_slot(1) == 2);
    assert(sent[0].buttons == 8 && sent[0].lx == 128);
    assert(sent[1].buttons == 4 && sent[1].lx == 255 && hid_reports_sent() == 4);
    uint8_t data[9]{};
    for (int p = 0; p < 2; ++p) {
        assert(getReport(p, 0, HID_REPORT_TYPE_INPUT, data, sizeof data) == 8);
        assert(!memcmp(data, &sent[p], sizeof(Report)));
    }
    assert(!getReport(2, 0, HID_REPORT_TYPE_INPUT, data, 8));
    assert(!getReport(1, 1, HID_REPORT_TYPE_INPUT, data, 8));

    // A busy P1 and then a rejected P2 transfer must not block their peers.
    ready[0] = false;
    pads[2].in.buttons = GIP_BTN_A;
    hid_task();
    assert(transfers[0] == 2 && transfers[1] == 3 && sent[1].buttons == 8);
    ready[0] = true;
    accept[1] = false;
    pads[6].stage = PAD_FREE;
    hid_task();
    assert(hid_pad_slot(0) == -1 && hid_pad_slot(1) == 2);
    assert(!memcmp(&sent[0], &neutral, sizeof neutral));
    assert(transfers[0] == 3 && transfers[1] == 3 && hid_reports_sent() == 6);

    accept[1] = true;
    pads[7].stage = PAD_READY;
    pads[7].in.guide = true;
    hid_task();
    pads[0].stage = PAD_READY; // Wait for a vacancy even with a lower radio slot.
    pads[0].in.rt = 900;
    hid_task();
    assert(hid_pad_slot(0) == 7 && hid_pad_slot(1) == 2);
    pads[2].stage = PAD_FREE;
    hid_task();
    assert(hid_pad_slot(0) == 7 && hid_pad_slot(1) == 0);
    assert(sent[0].system == 16 && sent[1].buttons == 0x80);
    hid_begin();
    assert(hid_slots() == 1 && hid_pad_slot(0) == 0 && hid_pad_slot(1) == -1);
    assert(!getReport(1, 0, HID_REPORT_TYPE_INPUT, data, 8));
    dual_begin();
    assert(hid_pad_slot(0) == 0 && hid_pad_slot(1) == 7 && !hid_reports_sent());
}

int main() {
    descriptors();
    mappings();
    lifetime();
    dual();
    puts("Passed Switch wired and Dual descriptors, remapping, independent transfers and player handoff");
}
