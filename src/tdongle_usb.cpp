// One TinyUSB device for all CrossPad profiles. The USB task only sees a new
// descriptor set once the old device has detached and the new one is ready.
#ifdef TDONGLE_S3
#include "tdongle_usb.h"
#include "hid.h"
#include "usb_profiles.h"
#include "configurator.h"
#include "nintendo.h"
#include "dlog.h"
#include <Preferences.h>
#include <atomic>

using tdongle::Mode;
using tdongle::UsbChange;

// Keep the existing three-slot update format. An upgrade first comes up in
// the profile selected by the previous firmware's OTA boot record.
#if defined(TDONGLE_DEFAULT_SWITCH2)
static constexpr Mode fallback = Mode::Switch2;
#define USB_TAG "SWITCH2"
#elif defined(TDONGLE_DEFAULT_XINPUT)
static constexpr Mode fallback = Mode::XInput;
#define USB_TAG "XINPUT"
#else
static constexpr Mode fallback = Mode::Hid;
#define USB_TAG "HID"
#endif
extern "C" const char tdongle_app_tag[] __attribute__((section(".rodata_custom_desc"), used))
    = "TD-S3:XBOX:1:" USB_TAG;

namespace {
struct Profile {
  void (*prepare)();
  void (*task)();
  int (*slots)();
  int (*slot)(int);
  uint32_t (*reports)();
  uint32_t (*rumble)();
  int maxSlots;
};

constexpr Profile profiles[] = {
  {usbHid::hid_begin, usbHid::hid_task, usbHid::hid_slots, usbHid::hid_pad_slot,
   usbHid::hid_reports_sent, usbHid::hid_rumble_msgs, MAX_PADS},
  {usbXinput::hid_begin, usbXinput::hid_task, usbXinput::hid_slots, usbXinput::hid_pad_slot,
   usbXinput::hid_reports_sent, usbXinput::hid_rumble_msgs, 4},
  {usbSwitch::hid_begin, usbSwitch::hid_task, usbSwitch::hid_slots, usbSwitch::hid_pad_slot,
   usbSwitch::hid_reports_sent, usbSwitch::hid_rumble_msgs, 1},
  {usbWired::hid_begin, usbWired::hid_task, usbWired::hid_slots, usbWired::hid_pad_slot,
   usbWired::hid_reports_sent, usbWired::hid_rumble_msgs, 1},
  {usbWired::dual_begin, usbWired::hid_task, usbWired::hid_slots, usbWired::hid_pad_slot,
   usbWired::hid_reports_sent, usbWired::hid_rumble_msgs, 2}
};
static_assert(sizeof profiles / sizeof *profiles == tdongle::outputCount, "Missing USB profile");

UsbChange change(fallback);
Preferences prefs;
std::atomic<Mode> active{fallback};
std::atomic<bool> attached{false}, configured{false};
char boardSerial[13];

const Profile &current() { return profiles[static_cast<uint8_t>(active.load())]; }

bool validHidInstance(uint8_t instance) {
  return instance == 0 || (instance == 1 && active == Mode::SwitchDual);
}

void prepare() {
  profiles[static_cast<uint8_t>(change.target)].prepare();
  active = change.target;
  configured = false;
  attached = true;
}

// HID and Switch 2 both use a composite device with interface associations.
constexpr tusb_desc_device_t composite(uint16_t vid, uint16_t pid, uint16_t release) {
  return {sizeof(tusb_desc_device_t), TUSB_DESC_DEVICE, 0x0200, 0xef, 2, 1, 64,
          vid, pid, release, 1, 2, 3, 1};
}
constexpr auto hidDevice = composite(0x303a, 0x4010, 0x0100);
constexpr auto proDevice = composite(0x057e, 0x2069, 0x0210);
}  // namespace

namespace tdongle {
Mode outputMode() { return change.target; }
bool usbChanging() { return change.busy(); }
void refreshLayout() {
  if (!change.busy()) change.request(active.load(), millis(), false);
}
bool serialActive() { return !change.busy() && active == Mode::Hid && hid_mounted(); }

bool setModes(Input input, Mode output, bool fromSerial) {
  if (static_cast<uint8_t>(output) >= outputCount || input > Input::Ble) return false;
  const bool switchUsb = output != change.target;
  if (switchUsb && prefs.putUChar("output", static_cast<uint8_t>(output)) != 1) return false;
  if (input != input_mode() && !input_save(input)) {
    if (switchUsb && prefs.putUChar("output", static_cast<uint8_t>(change.target)) != 1)
      dlog("USB mode rollback failed");
    return false;
  }
  if (switchUsb) change.request(output, millis(), fromSerial);
  return true;
}
}  // namespace tdongle

void hid_begin() {
  if (prefs.begin("td-usb", false))
    change.target = tdongle::savedMode(prefs.getUChar("output", 0xff), fallback);
  uint8_t mac[6] = {};
  esp_efuse_mac_get_default(mac);
  snprintf(boardSerial, sizeof boardSerial, "%02X%02X%02X%02X%02X%02X",
           mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
  USBSerial.begin();
  USBSerial.setTxTimeoutMs(0);
  USB.webUSB(false);
  prepare();
  if (!USB.begin()) dlog("USB initialization failed");
}

void hid_task() {
  const uint32_t now = millis();
  if (!change.busy() && active == Mode::Hid && usbHid::needsSlots())
    tdongle::refreshLayout();

  switch (change.poll(now)) {
    case UsbChange::Step::Detach:
      attached = false;
      configured = false;
      tud_disconnect();
      configurator_reset();
      if (active == Mode::Switch2) usbSwitch::resetSession();
      return;
    case UsbChange::Step::Attach:
      // Discard bytes from the previous serial session before opening a new one.
      while (USBSerial.available() > 0) USBSerial.read();
      prepare();
      tud_connect();
      return;
    case UsbChange::Step::Idle: break;
  }
  if (!attached || !configured) return;
  if (!tud_mounted() && active == Mode::Hid) usbHid::invalidate();
  current().task();
}

bool tdongle_xinput_active() { return attached && active == Mode::XInput; }
int hid_pad_slot(int index) { return current().slot(index); }
int hid_slots() { return current().slots(); }
int hid_max_slots() { return current().maxSlots; }
void hid_request_slots(int) {}  // USB HID expands automatically on a live join.
bool hid_mounted() { return attached && configured && tud_mounted(); }
bool hid_suspended() { return hid_mounted() && tud_suspended(); }
bool hid_wake_host() {
  return (active == Mode::Hid || active == Mode::XInput) && hid_suspended() && tud_remote_wakeup();
}
uint32_t hid_reports_sent() { return current().reports(); }
uint32_t hid_rumble_msgs() { return current().rumble(); }
int xinput_style() { return usbXinput::xinput_style(); }
void xinput_set_style(int style) { usbXinput::xinput_set_style(style); }

// A software detach can leave tud_mounted() true until the next bus reset.
// Only enable reports after a fresh SET_CONFIGURATION. Preserve core events.
extern "C" void __real_tud_mount_cb(void);
extern "C" void __wrap_tud_mount_cb(void) {
  if (attached) configured = true;
  __real_tud_mount_cb();
}

extern "C" const uint8_t *tud_descriptor_device_cb() {
  switch (active.load()) {
    case Mode::XInput: return usbXinput::deviceDescriptor();
    case Mode::SwitchDual:
    case Mode::Switch: return usbWired::deviceDescriptor();
    case Mode::Switch2: return reinterpret_cast<const uint8_t *>(&proDevice);
    default: return reinterpret_cast<const uint8_t *>(&hidDevice);
  }
}

extern "C" const uint8_t *tud_descriptor_configuration_cb(uint8_t index) {
  if (index) return nullptr;
  switch (active.load()) {
    case Mode::XInput: return usbXinput::configurationDescriptor(index);
    case Mode::SwitchDual:
    case Mode::Switch: return usbWired::configurationDescriptor();
    case Mode::Switch2: return usbSwitch::configurationDescriptor();
    default: return usbHid::configurationDescriptor();
  }
}

extern "C" const uint16_t *tud_descriptor_string_cb(uint8_t index, uint16_t lang) {
  const Mode mode = active.load();
  if (mode == Mode::XInput) return usbXinput::stringDescriptor(index, lang);
  if (mode == Mode::Switch || mode == Mode::SwitchDual) return usbWired::stringDescriptor(index, lang);
  static uint16_t buf[32];
  if (index == 0) {
    buf[0] = (TUSB_DESC_STRING << 8) | 4;
    buf[1] = 0x0409;
    return buf;
  }
  const bool pro = mode == Mode::Switch2;
  const char *s = nullptr;
  switch (index) {
    case 1: s = pro ? "T-Dongle Xbox Bridge" : "T-Dongle-S3"; break;
    case 2: s = pro ? "Switch 2 Pro Controller" : "CrossPad"; break;
    case 3: s = pro ? usbSwitch::serialNumber() : boardSerial; break;
    case 4: if (!pro) s = "TinyUSB HID"; break;
    case 5: if (!pro) s = "TinyUSB CDC"; break;
  }
  if (!s) return nullptr;
  size_t n = strnlen(s, 31);
  buf[0] = (TUSB_DESC_STRING << 8) | (2 + 2 * n);
  for (size_t i = 0; i < n; ++i) buf[i+1] = s[i];
  return buf;
}

extern "C" const uint8_t *tud_hid_descriptor_report_cb(uint8_t instance) {
  if (!validHidInstance(instance)) return nullptr;
  switch (active.load()) {
    case Mode::SwitchDual:
    case Mode::Switch: return usbWired::reportDescriptor();
    case Mode::Switch2: return usbSwitch::reportDescriptor();
    case Mode::Hid: return usbHid::reportDescriptor();
    default: return nullptr;
  }
}

extern "C" uint16_t tud_hid_get_report_cb(uint8_t instance, uint8_t id, hid_report_type_t type,
                                           uint8_t *data, uint16_t length) {
  if (!attached || !validHidInstance(instance)) return 0;
  switch (active.load()) {
    case Mode::SwitchDual:
    case Mode::Switch: return usbWired::getReport(instance, id, type, data, length);
    case Mode::Switch2: return usbSwitch::getReport(id, type, data, length);
    default: return 0;
  }
}

extern "C" void tud_hid_set_report_cb(uint8_t instance, uint8_t id, hid_report_type_t type,
                                       const uint8_t *data, uint16_t length) {
  if (!attached || !configured || !validHidInstance(instance)) return;
  switch (active.load()) {
    case Mode::SwitchDual:
    case Mode::Switch: return usbWired::setReport(id, type, data, length);
    case Mode::Switch2: return usbSwitch::setReport(id, type, data, length);
    case Mode::Hid: return usbHid::setReport(id, type, data, length);
    default: return;
  }
}

extern "C" bool tinyusb_vendor_control_request_cb(uint8_t port, uint8_t stage,
                                                  const tusb_control_request_t *request) {
  if (!attached) return false;
  switch (active.load()) {
    case Mode::XInput: return usbXinput::vendorRequest(port, stage, request);
    case Mode::Switch2: return usbSwitch::vendorRequest(port, stage, request);
    default: return false;
  }
}
#endif
