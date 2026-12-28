# CrossPad

CrossPad turns a **LILYGO T-Dongle-S3** into a USB receiver for Xbox One and Xbox Series controllers over native Xbox Wireless. The dongle handles pairing and sends gamepad input over USB. No companion app is required to play.

In **Mixed** mode, CrossPad also listens for Switch 2 Pro Controllers and individual Joy-Con 2 controllers over Bluetooth LE. **Nintendo input is experimental.** Both Joy-Con 2 halves paired in a development build, but neither delivered playable input during testing. For Xbox Wireless alone, hold BOOT for 5 seconds and release before 8 seconds.

![CrossPad on the T-Dongle-S3 showing waiting, pairing, mixed XInput and Switch 2 Pro screens](docs/tdongle/board-previews.svg)

*Simulated [LCD screens](docs/tdongle/status.png) on [LILYGO’s product photo](https://lilygo.cc/cdn/shop/files/T-Dongle-LILYGO_2.jpg?v=1706175550). The player counts and signal readings are examples.*

## [Open the USB configurator](https://grippy98.github.io/CrossPad/)

Open the site in desktop Chrome or Edge. With CrossPad in **USB HID** mode on **v0.2.0-beta.1 or later**, choose **Pair controller** from any tab. If disconnected, select **CrossPad** in the serial port picker. Pairing starts automatically after the site verifies the connection. Follow the on-screen instructions, watch for the player number and controller name, or choose **Stop pairing** to end the countdown early.

| USB output | Configure and pair on the web | Pair with BOOT | Flash from the web |
|---|---|---|---|
| USB HID | Yes | Yes | Yes |
| Windows XInput | Switch to USB HID first | Yes | Yes |
| Switch 2 Pro | Switch to USB HID first | Yes | Yes |

Flashing temporarily stops gameplay. All three modes can enter the ESP32-S3 bootloader, which provides its own USB port.

Choose **Connect USB** to test buttons, sticks, triggers and Xbox rumble without starting pairing. You can switch modes or use **Button mapping → Swap A/B → Save mapping**. One layout applies to all players and USB modes. With no controller connected, the preview selector shows the available layouts. [Setup and limitations](T-Dongle-S3.md#web-configurator) · [Web source and protocol](web/README.md)

## Install

The web installer serves [v0.2.0-beta.1](https://github.com/Grippy98/CrossPad/releases/tag/v0.2.0-beta.1). The Joy-Con 2 changes on `main` are under development. Installing the published version over a development build replaces those changes.

Use the **standard 16 MB T-Dongle-S3 with a 160 × 80 display**. Choose **Flash firmware** in the [web configurator](https://grippy98.github.io/CrossPad/). If connected in USB HID mode, select **Restart in bootloader**. From any running CrossPad mode, including Switch 2 Pro, you can also hold **BOOT for 10 seconds** until the display goes dark. For a new board, hold BOOT while plugging it in, then release.

Choose **Select bootloader port** and pick **Espressif USB JTAG/serial**. **Update applications** preserves settings on a matching installation. **Full install** is for a new board or a reset and **erases pairings and settings**. Follow the [browser installation guide](T-Dongle-S3.md#flash-firmware-in-the-browser) through verification before unplugging.

For a command-line installation, download the [CrossPad firmware and checksums](https://github.com/Grippy98/CrossPad/releases) and [verify the files](T-Dongle-S3.md#verify-the-download).

| Installation | Image | Address |
|---|---|---|
| [First install or full reinstall](T-Dongle-S3.md#first-install-or-full-reinstall) | `CrossPad-T-Dongle-S3.bin` | `0x0` |
| [Update a matching three-slot installation](T-Dongle-S3.md#updating-an-existing-three-mode-bridge) | `CrossPad-T-Dongle-S3-apps.bin` | `0x10000` |

Before using the update image manually, verify the existing partition table as described in the [installation guide](T-Dongle-S3.md#updating-an-existing-three-mode-bridge).

To build both images from source, install PlatformIO Core 6, Python 3 and esptool 5. Run these commands from the repository root.

```sh
pio run
python3 tools/pack_tdongle.py
```

The images and checksums are in `dist/tdongle-s3/`. Use the combined image for installation. PlatformIO's ordinary upload command writes only one application.

## Connect a controller

1. Plug in CrossPad with BOOT released. A fresh install starts in USB HID with Mixed input.
2. **Tap BOOT** while the display is lit to cycle through USB HID, XInput for Windows and experimental Switch 2 Pro output. Each selection restarts the dongle. If the display is asleep, the first tap wakes it.
3. **Hold BOOT for 1.5 seconds**, then release it when the display says “Release now.” The pairing window lasts 60 seconds.
4. Hold **Pair** on the Xbox controller until the Xbox light flashes quickly. For a Switch 2 controller in Mixed mode, hold **SYNC** until the player lights cycle. Each Joy-Con 2 is a separate sideways gamepad.

CrossPad remembers the USB output, input setting and paired controllers. The [controls and compatibility guide](T-Dongle-S3.md) covers the display, player limits, button mappings and serial pairing.

## Xbox rumble

**Both grips and both impulse triggers worked on a physical Xbox Wireless controller in USB HID mode.** For a quick test, install the Python `hidapi` package and run the following with an Xbox controller connected as player 1.

```sh
python3 tools/rumble.py --player 1 --pattern motors
```

The tester pulses the left grip, right grip, left trigger and right trigger in order. A game must support the [CrossPad output report](T-Dongle-S3.md#xbox-rumble) to drive rumble in HID mode. For Windows games, XInput accepts the two standard grip motors. Windows gameplay is still unverified.

## Test status

- **Xbox Wireless** — macOS detected all three USB modes on a standard T-Dongle-S3. A paired Xbox controller sent input in HID mode. Some wireless reports were missed.
- **Joy-Con 2** — both halves were saved alongside the Xbox controller, but the dongle timed out waiting for input. A saved controller only appears as a player once CrossPad receives usable input. The latest changes to BLE startup still need a hardware check.
- **Web installer** — both installation paths passed in a browser with a simulated USB device. Physical updates used the command-line tool.

Switch 2 Pro Controller input, mixed gameplay, Switch 2 console recognition and Windows game compatibility remain unverified. See [hardware and software tests](T-Dongle-S3.md#what-was-verified).

## Credits

CrossPad builds on [hiuih’s T-Embed Xbox Wireless Bridge](https://github.com/hiuih/tembed-xbox-wireless-bridge), [xone](https://github.com/medusalix/xone) and [xow](https://github.com/medusalix/xow). The [original board guide](docs/upstream-README.md) and [Xbox Wireless protocol notes](docs/PROTOCOL.md) are preserved for reference. See the [Switch 2 sources and licenses](third_party/Switch2/README.md) for PadBridge-S3, PicoSwitch2 and the Bluetooth LE references.

CrossPad is an independent project unaffiliated with Microsoft, Nintendo or LILYGO.
