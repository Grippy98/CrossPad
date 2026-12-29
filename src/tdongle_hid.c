// Arduino-ESP32 precompiles TinyUSB with one HID interface. Build just its
// HID class here so TinyUSB also allocates state and buffers for player two.
#ifdef TDONGLE_S3
#include "tusb_option.h"
#if TUSB_VERSION_MAJOR != 0 || TUSB_VERSION_MINOR != 16 || TUSB_VERSION_REVISION != 0
#error Check the vendored HID class against the new TinyUSB version
#endif
#undef CFG_TUD_HID
#define CFG_TUD_HID 2
#include "../third_party/TinyUSB/hid_device.c"
#endif
