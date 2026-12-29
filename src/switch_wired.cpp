// SPDX-License-Identifier: MIT
// Original Nintendo Switch wired HID profile. Descriptor strings adapted
// from GP2040-CE's drivers/switch/SwitchDescriptors.h (Jason Skuby, 2021).
#ifdef TDONGLE_S3
#include "remap.h"
#include "switch_wired_report.h"
#include "usb_profiles.h"

namespace usbWired {
namespace {
using switch_wired::Report;
static_assert(CFG_TUD_HID && CFG_TUD_HID_BUFSIZE >= 64, "Switch wired HID endpoint size");
int activeSlot[2] = {-1, -1};
uint8_t players = 1;
uint32_t reports;
portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
Report snapshot[2];

Report sample(uint8_t player) {
    // A disconnect leaves the other player on their existing USB interface.
    int &slot = activeSlot[player];
    slot = switch_wired::selectSlot(slot, gip_pad, activeSlot[1 - player]);
    const PadInput input = slot < 0 ? PadInput{} : remap_apply(gip_pad(slot).in);
    const Report report = switch_wired::input(input);
    // The TinyUSB task can receive GET_REPORT during a gamepad update.
    portENTER_CRITICAL(&mux);
    snapshot[player] = report;
    portEXIT_CRITICAL(&mux);
    return report;
}

void prepare(uint8_t count) {
    players = count;
    reports = 0;
    activeSlot[0] = activeSlot[1] = -1;
    for (uint8_t i = 0; i < players; ++i) sample(i);
}
}  // namespace

const uint8_t *deviceDescriptor() { return switch_wired::device; }
const uint8_t *configurationDescriptor() {
    return players == 2 ? reinterpret_cast<const uint8_t *>(&switch_wired::dualConfig)
                        : reinterpret_cast<const uint8_t *>(&switch_wired::config);
}
const uint8_t *reportDescriptor() { return switch_wired::hid; }
const uint16_t *stringDescriptor(uint8_t index, uint16_t) {
    static const uint16_t language[] = {0x0304, 0x0409};
    if (!index) return language;
    if (index > 2) return nullptr;
    static uint16_t buffer[1 + sizeof("POKKEN CONTROLLER")];
    const char *s = index == 1 ? "HORI CO.,LTD." : "POKKEN CONTROLLER";
    const size_t n = strlen(s);
    buffer[0] = 0x0300 | (2 * n + 2);
    for (size_t i = 0; i < n; ++i) buffer[1 + i] = s[i];
    return buffer;
}

uint16_t getReport(uint8_t instance, uint8_t id, hid_report_type_t type, uint8_t *data, uint16_t length) {
    if (instance >= players || id || type != HID_REPORT_TYPE_INPUT || !data || !length) return 0;
    if (length > sizeof(Report)) length = sizeof(Report);
    portENTER_CRITICAL(&mux);
    memcpy(data, &snapshot[instance], length);
    portEXIT_CRITICAL(&mux);
    return length;
}

// This wired profile declares an OUT report but has no rumble motors.
void setReport(uint8_t, hid_report_type_t, const uint8_t *, uint16_t) {}

void hid_begin() { prepare(1); }
void dual_begin() { prepare(2); }

void hid_task() {
    for (uint8_t i = 0; i < players; ++i) {
        const Report report = sample(i);
        if (tud_hid_n_ready(i) && tud_hid_n_report(i, 0, &report, sizeof report)) ++reports;
    }
}

int hid_slots() { return players; }
int hid_pad_slot(int index) { return index >= 0 && index < players ? activeSlot[index] : -1; }
uint32_t hid_reports_sent() { return reports; }
uint32_t hid_rumble_msgs() { return 0; }
}  // namespace usbWired
#endif
