#pragma once
// T-Dongle USB profiles. Only the dispatcher registers TinyUSB callbacks.
#include <stdint.h>
extern "C" {
#include "tusb.h"
}

namespace usbHid {
void hid_begin();
void hid_task();
void invalidate();
bool needsSlots();
int hid_slots();
int hid_pad_slot(int index);
uint32_t hid_reports_sent();
uint32_t hid_rumble_msgs();
const uint8_t *configurationDescriptor();
const uint8_t *reportDescriptor();
void setReport(uint8_t id, hid_report_type_t type, const uint8_t *data, uint16_t length);
}

namespace usbXinput {
void hid_begin();
void hid_task();
int hid_slots();
int hid_pad_slot(int index);
uint32_t hid_reports_sent();
uint32_t hid_rumble_msgs();
int xinput_style();
void xinput_set_style(int style);
const uint8_t *deviceDescriptor();
const uint8_t *configurationDescriptor(uint8_t index);
const uint16_t *stringDescriptor(uint8_t index, uint16_t lang);
bool vendorRequest(uint8_t port, uint8_t stage, const tusb_control_request_t *request);
}

namespace usbSwitch {
void hid_begin();
void hid_task();
void resetSession();
int hid_slots();
int hid_pad_slot(int index);
uint32_t hid_reports_sent();
uint32_t hid_rumble_msgs();
const char *serialNumber();
const uint8_t *configurationDescriptor();
const uint8_t *reportDescriptor();
uint16_t getReport(uint8_t id, hid_report_type_t type, uint8_t *data, uint16_t length);
void setReport(uint8_t id, hid_report_type_t type, const uint8_t *data, uint16_t length);
bool vendorRequest(uint8_t port, uint8_t stage, const tusb_control_request_t *request);
}

namespace usbWired {
void hid_begin();
void dual_begin();
void hid_task();
int hid_slots();
int hid_pad_slot(int index);
uint32_t hid_reports_sent();
uint32_t hid_rumble_msgs();
const uint8_t *deviceDescriptor();
const uint16_t *stringDescriptor(uint8_t index, uint16_t lang);
const uint8_t *configurationDescriptor();
const uint8_t *reportDescriptor();
uint16_t getReport(uint8_t instance, uint8_t id, hid_report_type_t type, uint8_t *data, uint16_t length);
void setReport(uint8_t id, hid_report_type_t type, const uint8_t *data, uint16_t length);
}
