# TinyUSB HID device class

[hid_device.c](hid_device.c) is the unmodified [TinyUSB 0.16.0 HID class](https://github.com/hathach/tinyusb/blob/1eb6ce784ca9b8acbbe43dba9f1d9c26c2e80eb0/src/class/hid/hid_device.c). Its MIT license is in the source. The adjacent header forwards to the copy in Arduino-ESP32.

The Arduino-ESP32 SDK used by PlatformIO espressif32 6.9.0 ships this driver as a precompiled object with one HID instance. [tdongle_hid.c](../../src/tdongle_hid.c) builds the same driver for two interfaces on the T-Dongle. The rest of TinyUSB comes from the SDK. When upgrading the framework, check that the new driver matches the SDK and that the firmware map resolves `hidd_open` and `tud_hid_n_report` to `tdongle_hid.c.o`.
