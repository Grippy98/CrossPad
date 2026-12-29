# CrossPad

CrossPad turns a **LILYGO T-Dongle-S3** into a USB receiver for Xbox One and Xbox Series controllers over Xbox Wireless. Plug it into your computer or console, pair a controller and choose a USB output with the BOOT button.

This branch adds **Switch Dual** for two players on an original Switch dock. [Build and install the development firmware](T-Dongle-S3.md#build-and-test) and tap BOOT until **SWITCH DUAL** appears. The [console test](T-Dongle-S3.md#test-switch-dual) still needs a physical Switch.

![CrossPad on the T-Dongle-S3 showing waiting, pairing, mixed XInput and Switch 2 Pro screens](docs/tdongle/board-previews.svg)

[USB configurator](https://grippy98.github.io/CrossPad/) · [Firmware releases](https://github.com/Grippy98/CrossPad/releases) · [Board guide](T-Dongle-S3.md)

## Get started

1. Use the standard **16 MB T-Dongle-S3** with a 160 × 80 screen. Open the [configurator](https://grippy98.github.io/CrossPad/) in desktop Chrome or Edge and choose **Flash firmware**. Follow the [installation guide](T-Dongle-S3.md#flash-firmware-in-the-browser). **Full install erases saved settings and pairings.**
2. Plug in the dongle with BOOT released. A fresh install starts in USB HID with Mixed input. CrossPad remembers both settings.
3. Hold **BOOT for 1.5 seconds** and release when the screen says “Release now.” Hold **Pair** on the Xbox controller until the Xbox light flashes quickly. A player number appears when the controller connects.
4. To change USB output, **tap BOOT** while the screen is on. The screen sleeps after 30 seconds. The first tap wakes it.

## Modes

The web installer serves [v0.2.0-beta.1](https://github.com/Grippy98/CrossPad/releases/tag/v0.2.0-beta.1). **Live mode switching, BLE only and original Switch output are on `main`** and still need hardware testing.

| USB output in BOOT order | Use with | Players |
|---|---|---|
| USB HID | Computers and the web configurator | Up to 8 report IDs |
| XInput | Windows games | Up to 4 |
| Switch 2 Pro | Switch 2 dock, experimental | 1 |
| Switch (wired) | Original Switch dock, experimental | 1 |
| Switch Dual | Original Switch dock, experimental, `dev/switch-dual` | 2 USB interfaces |

On `main`, changing output reconnects USB without rebooting the dongle. A game may need to rediscover the controller. The published firmware restarts on mode changes.

Hold **BOOT for 5 seconds** and release before 8 seconds to cycle through **Mixed → Xbox only → BLE only**. Mixed listens for Xbox Wireless and Switch 2 controllers together. Changing input disconnects controllers on the disabled radio and keeps their pairings.

**Nintendo input is experimental.** Switch 2 Pro Controllers and Joy-Con 2 use Bluetooth LE. Hold **SYNC** during pairing. Each Joy-Con 2 is a separate sideways gamepad. Both halves paired in testing, but neither sent usable input. Original Switch controllers need Bluetooth Classic, which the ESP32-S3 lacks. The wired Switch option connects CrossPad to the console.

## Configure and test

Choose **USB HID**, then open the [configurator](https://grippy98.github.io/CrossPad/). Select **CrossPad** in the serial port picker.

- **Pair controller** opens a 60-second pairing window.
- **Connect USB** lets you test buttons, sticks, triggers and Xbox rumble.
- **Button mapping → Swap A/B → Save mapping** swaps A and B for all players and outputs.
- **Device settings** lets you change input and USB output. Only USB HID exposes the configuration port. You can pair with BOOT or enter the bootloader from any output.

Both grips and both impulse triggers worked with a physical Xbox controller in HID mode. Games need to support the [CrossPad rumble report](T-Dongle-S3.md#xbox-rumble). XInput supports the two grip motors. See [hardware test results](T-Dongle-S3.md#what-was-verified) for current limitations.

## Build from source

Install PlatformIO Core 6, Python 3 and esptool 5. Run these commands from the repository root.

```sh
pio run
python3 tools/pack_tdongle.py
```

The images and checksums are in `dist/tdongle-s3/`. Use the combined image for your board. PlatformIO’s ordinary upload writes only one application slot.

| Installation | Image | Address |
|---|---|---|
| [First install or full reinstall](T-Dongle-S3.md#first-install-or-full-reinstall) | `CrossPad-T-Dongle-S3.bin` | `0x0` |
| [Update a matching three-slot installation](T-Dongle-S3.md#updating-an-existing-three-mode-bridge) | `CrossPad-T-Dongle-S3-apps.bin` | `0x10000` |

[Verify the download](T-Dongle-S3.md#verify-the-download) and check the partition table before a manual update.

## Credits

CrossPad builds on [hiuih’s T-Embed Xbox Wireless Bridge](https://github.com/hiuih/tembed-xbox-wireless-bridge), [xone](https://github.com/medusalix/xone) and [xow](https://github.com/medusalix/xow). The wired Switch profile uses [GP2040-CE](third_party/Switch/README.md). See [Switch 2 sources and licenses](third_party/Switch2/README.md) for PadBridge-S3, PicoSwitch2 and the Bluetooth LE references.

[Board photo by LILYGO](https://lilygo.cc/cdn/shop/files/T-Dongle-LILYGO_2.jpg?v=1706175550) · [Original board guide](docs/upstream-README.md) · [Xbox Wireless protocol notes](docs/PROTOCOL.md)
