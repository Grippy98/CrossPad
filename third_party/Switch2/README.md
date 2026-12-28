# Switch 2 USB mode

The two-interface USB descriptors, device and calibration responses, command
parser, ordinary controller registration and input report layouts in
`src/switch2/`, `src/switch2.cpp` and `src/switch2_report.h` are adapted from
the following projects.

- [PadBridge-S3](https://github.com/ghkjgod/PadBridge-S3/tree/3935a94e29e936929afa25baeb30025b4c783b2c/adapter/main)
  by ghkjgod, especially `pro2.c`, `pro2.h`, `pro2_usb.c` and `usb_pad.c`.
  These adaptations carry the upstream [Apache License 2.0](Apache-2.0.txt)
  for the Pro 2 components and the [MIT notice](PadBridge-MIT.txt) for
  PadBridge-S3.
- [PicoSwitch2](https://github.com/notsosaelin/PicoSwitch2/tree/34fc339c108406468943162deb9c1985b7e0e094/firmware/src/console/pro2)
  by notsosaelin and contributors, [Apache License 2.0](Apache-2.0.txt).

Changes for the T-Dongle-S3 include a C++11 port, an Arduino TinyUSB transport
for 64-byte buffers, locally generated device identity, direct Xbox input
mapping, single-controller selection and host tests. Only wired input is
implemented. No retail identity, factory dump or persistent host key is
included. This is an independent interoperability project.

## Switch 2 Bluetooth LE input

The receiver is separate from the USB emulation above. Its state machine, input
conversion and tests are in `src/nintendo*` and `tools/test_nintendo*`.
The receiver uses [NimBLE-Arduino 1.4.3](https://github.com/h2zero/NimBLE-Arduino/tree/1.4.3)
as a BLE central. These were the main protocol and interoperability references.

- [ndeadly's Switch 2 controller research](https://github.com/ndeadly/switch2_controller_research/tree/master)
  documents the BLE advertisement, commands, pairing and input report.
- [Bluepad32 Switch 2 parser](https://github.com/ricardoquesada/bluepad32/blob/main/src/components/bluepad32/parser/uni_hid_parser_switch2.c)
  by MegaCadeDev ([Apache 2.0](Apache-2.0.txt)) informed setup order,
  input subscriptions and controller identification.
- [MukiEX's Joy-Con 2 Dongle](https://github.com/MukiEX/joycon2-dongle)
  provided hardware notes and a working reference for NimBLE on this board.
- [linux-switch2 protocol notes](https://github.com/novakpetya/linux-switch2/blob/main/PROTOCOL.md)
  and [SDL](https://github.com/libsdl-org/SDL/blob/main/src/joystick/hidapi/SDL_hidapi_switch2.c)
  informed stick calibration and horizontal orientation.
