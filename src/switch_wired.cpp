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
int activeSlot = -1;
uint32_t reports;
portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
Report snapshot;

Report sample() {
    activeSlot = switch_wired::selectSlot(activeSlot, gip_pad);
    const PadInput input = activeSlot < 0 ? PadInput{} : remap_apply(gip_pad(activeSlot).in);
    const Report report = switch_wired::input(input);
    // The TinyUSB task can receive GET_REPORT during a gamepad update.
    portENTER_CRITICAL(&mux);
    snapshot = report;
    portEXIT_CRITICAL(&mux);
    return report;
}
}  // namespace

const uint8_t *deviceDescriptor() { return switch_wired::device; }
const uint8_t *configurationDescriptor() { return switch_wired::config; }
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

uint16_t getReport(uint8_t id, hid_report_type_t type, uint8_t *data, uint16_t length) {
    if (id || type != HID_REPORT_TYPE_INPUT || !data || !length) return 0;
    if (length > sizeof snapshot) length = sizeof snapshot;
    portENTER_CRITICAL(&mux);
    memcpy(data, &snapshot, length);
    portEXIT_CRITICAL(&mux);
    return length;
}

// This wired profile declares an OUT report but has no rumble motors.
void setReport(uint8_t, hid_report_type_t, const uint8_t *, uint16_t) {}

void hid_begin() {
    reports = 0;
    activeSlot = -1;
    sample();
}

void hid_task() {
    const Report report = sample();
    if (tud_hid_ready() && tud_hid_report(0, &report, sizeof report)) ++reports;
}

int hid_slots() { return 1; }
int hid_pad_slot(int index) { return index == 0 ? activeSlot : -1; }
uint32_t hid_reports_sent() { return reports; }
uint32_t hid_rumble_msgs() { return 0; }
}  // namespace usbWired
#endif
