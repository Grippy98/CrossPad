// SPDX-License-Identifier: Apache-2.0
// Wired Pro Controller 2 input for Arduino-ESP32 2.0 / TinyUSB 0.16.
// USB command handling and registration adapted from ghkjgod/PadBridge-S3,
// itself based on PicoSwitch2. See third_party/Switch2/ for changes and licenses.
#ifdef SWITCH2_MODE
#include "hid.h"
#include "remap.h"
#include "switch2_report.h"
#include <Preferences.h>
#include <USB.h>
#include <esp_random.h>
#include <mbedtls/aes.h>
#include <mbedtls/platform_util.h>
extern "C" {
#include "tusb.h"
#include "esp32-hal-tinyusb.h"
}

namespace {
using namespace switch2;

static_assert(CFG_TUD_HID && CFG_TUD_VENDOR && CFG_TUD_HID_BUFSIZE >= 64,
              "The Pro 2 profile needs both TinyUSB HID and vendor interfaces");

pro_device_t device;
pro_session_t session;
pro_rx_t rx;
uint32_t reports, lastRx;
volatile uint32_t rumbleMsgs;
int activeSlot = -1;
bool mounted = false;

// A fresh, locally administered controller address is generated on first
// use. Only this address is saved. It is independent of the Xbox radio ID.
void makeDevice() {
    Preferences prefs;
    const bool opened = prefs.begin("td-switch2", false);
    uint8_t address[6];
    if (!opened || prefs.getBytesLength("address") != sizeof address ||
        prefs.getBytes("address", address, sizeof address) != sizeof address) {
        esp_fill_random(address, sizeof address);
        address[5] = (address[5] & 0xfc) | 0x02; // address is in wire order
        if (!opened || prefs.putBytes("address", address, sizeof address) != sizeof address)
            Serial.println("Switch 2 controller identity is temporary (NVS unavailable)");
    }
    if (opened) prefs.end();
    pro_device(&device, address);
}

// Standard registration of this device with its wired host. Contribute fresh
// randomness for every session, using the SDK's mbedTLS AES implementation.
bool exchange(bool start, uint8_t key[16], const uint8_t in[16], uint8_t out[16]) {
    if (start) {
        esp_fill_random(out, 16);
        for (int i = 0; i < 16; i++) key[15 - i] = in[i] ^ out[i];
        return true;
    }
    uint8_t challenge[16];
    for (int i = 0; i < 16; i++) challenge[i] = in[15 - i];
    mbedtls_aes_context ctx;
    mbedtls_aes_init(&ctx);
    bool ok = mbedtls_aes_setkey_enc(&ctx, key, 128) == 0 &&
              mbedtls_aes_crypt_ecb(&ctx, MBEDTLS_AES_ENCRYPT, challenge, out) == 0;
    mbedtls_aes_free(&ctx);
    mbedtls_platform_zeroize(key, 16);
    mbedtls_platform_zeroize(challenge, sizeof challenge);
    return ok;
}

// The Arduino core creates the configuration header and the device strings.
// IF0 is HID, IF1 is a bulk channel for controller setup and calibration.
uint16_t interfaces(uint8_t *dst, uint8_t *itf) {
    constexpr uint16_t len = sizeof pro_config - TUD_CONFIG_DESC_LEN;
    memcpy(dst, pro_config + TUD_CONFIG_DESC_LEN, len);
    *itf += 2;
    return len;
}

uint8_t response[PRO_RESPONSE];
size_t txPos, txLen;

// The Arduino core ships with a 64-byte vendor TX FIFO. Calibration replies
// reach 96 bytes. Retain the unsent tail and preserve reply order on stalls.
bool drain() {
    while (txPos < txLen) {
        uint32_t n = tud_vendor_write(response + txPos, txLen - txPos);
        tud_vendor_write_flush();
        if (!n) return false;
        txPos += n;
    }
    if (txLen) mbedtls_platform_zeroize(response, txLen);
    txPos = txLen = 0;
    return true;
}

void commands() {
    const uint32_t now = millis();
    if ((rx.used || rx.discard) && now - lastRx > 1000)
        mbedtls_platform_zeroize(&rx, sizeof rx);
    if (!drain()) return;
    for (int i = 0; i < 256 && tud_vendor_available(); ++i) {
        // Do not append a new reply to a short packet still awaiting its IN transfer.
        if (tud_vendor_write_available() < CFG_TUD_VENDOR_TX_BUFSIZE) break;
        uint8_t byte;
        if (tud_vendor_read(&byte, 1) != 1) break;
        lastRx = now;
        const size_t n = rx.used + 1;
        if (!pro_feed(&rx, byte)) continue;
        txLen = pro_request(&session, &device, rx.data, n, response, exchange);
        mbedtls_platform_zeroize(rx.data, sizeof rx.data);
        if (!drain()) break;
    }
}
}  // namespace

extern "C" uint8_t const *tud_hid_descriptor_report_cb(uint8_t) {
    return switch2::pro_hid;
}

extern "C" uint16_t tud_hid_get_report_cb(uint8_t, uint8_t id, hid_report_type_t type,
                                           uint8_t *buffer, uint16_t len) {
    if (type != HID_REPORT_TYPE_INPUT || (id != 5 && id != 9)) return 0;
    uint8_t neutral[63];
    switch2::input(id, 0, nullptr, neutral);
    if (len > sizeof neutral) len = sizeof neutral;
    memcpy(buffer, neutral, len);
    return len;
}

extern "C" void tud_hid_set_report_cb(uint8_t, uint8_t id, hid_report_type_t type,
                                       const uint8_t *data, uint16_t len) {
    // Consume output packets but do not translate HD rumble to Xbox motors.
    if (type == HID_REPORT_TYPE_OUTPUT && (id == 2 || (!id && len && data[0] == 2)))
        ++rumbleMsgs;
}

// Arduino's tud_vendor_control_xfer_cb forwards requests here with WebUSB off.
extern "C" bool tinyusb_vendor_control_request_cb(uint8_t port, uint8_t stage,
                                                 tusb_control_request_t const *r) {
    if (r->bmRequestType_bit.type != TUSB_REQ_TYPE_VENDOR) return false;
    if (stage != CONTROL_STAGE_SETUP) return true;
    if (r->bmRequestType_bit.direction == TUSB_DIR_IN) {
        if (r->bRequest == 2) return tud_control_xfer(port, r, device.info, sizeof device.info);
        if (r->bRequest == 3) return tud_control_xfer(port, r, device.identity, sizeof device.identity);
    } else if (r->bRequest == 4 && !r->wLength) {
        return tud_control_status(port, r);
    }
    return false;
}

void hid_begin() {
    Serial.begin(115200);
    makeDevice();
    USB.webUSB(false);
    USB.VID(0x057e);
    USB.PID(0x2069);
    USB.usbClass(0xef);
    USB.usbSubClass(2);
    USB.usbProtocol(1);
    USB.usbVersion(0x0200);
    USB.firmwareVersion(0x0210);
    USB.productName("Switch 2 Pro Controller");
    USB.manufacturerName("T-Dongle Xbox Bridge");
    USB.serialNumber(device.serial);
    USB.usbAttributes(0); // bus powered, no wake advertisement
    USB.usbPower(500);
    if (tinyusb_enable_interface(USB_INTERFACE_CUSTOM, sizeof switch2::pro_config - TUD_CONFIG_DESC_LEN,
                                 interfaces) != ESP_OK || !USB.begin())
        Serial.println("Switch 2 USB initialization failed");
}

void hid_task() {
    activeSlot = switch2::selectSlot(activeSlot, gip_pad);
    if (!tud_mounted() || !tud_vendor_mounted()) {
        if (mounted) {
            mbedtls_platform_zeroize(&session, sizeof session);
            mbedtls_platform_zeroize(&rx, sizeof rx);
            mbedtls_platform_zeroize(response, sizeof response);
            txPos = txLen = 0;
            mounted = false;
        }
        return;
    }
    mounted = true;
    if (!tud_ready()) return;
    commands();
    if (!session.id || !tud_hid_ready()) return;
    uint8_t report[63];
    Pad pad{};
    if (activeSlot >= 0) {
        pad = gip_pad(activeSlot);
        pad.in = remap_apply(pad.in);
    }
    switch2::input(session.id, session.count, activeSlot < 0 ? nullptr : &pad, report);
    if (tud_hid_report(session.id, report, sizeof report)) {
        ++session.count;
        ++reports;
    }
}

int hid_pad_slot(int index) { return index == 0 ? activeSlot : -1; }
int hid_slots() { return 1; }
int hid_max_slots() { return 1; }
void hid_request_slots(int) {}
bool hid_mounted() { return tud_mounted(); }
bool hid_suspended() { return tud_suspended(); }
bool hid_wake_host() { return false; }
uint32_t hid_reports_sent() { return reports; }
uint32_t hid_rumble_msgs() { return rumbleMsgs; }
int xinput_style() { return 0; }
void xinput_set_style(int) {}
#endif
