# CrossPad

CrossPad turns a **LILYGO T-Dongle-S3** into a USB receiver for Xbox One and Xbox Series controllers over native Xbox Wireless. The dongle handles pairing and sends gamepad input over USB. No companion app is required to play.

In **Mixed** mode, CrossPad also listens for Switch 2 Pro Controllers and individual Joy-Con 2 controllers over Bluetooth LE. Nintendo input and mixed multiplayer are experimental. For Xbox Wireless alone, hold BOOT for 5 seconds and release before 8 seconds.

![CrossPad LCD previews showing pairing, a mixed controller list and Xbox-only play](docs/tdongle/status.png)

## [Open the USB configurator](https://grippy98.github.io/CrossPad/)

Use desktop Chrome with CrossPad in **USB HID** mode and firmware **v0.2.0-beta.1 or later**. Select **Connect USB** and pick CrossPad. Choose **Try demo** to preview Xbox Series, Switch 2 Pro and individual or paired Joy-Con 2 views without hardware.

Test buttons, sticks, triggers and Xbox rumble. Pair controllers, switch input and output modes, or choose **Button mapping → Swap A/B → Save mapping**. One layout is stored on the dongle for all players and USB modes. [Setup and limitations](T-Dongle-S3.md#web-configurator) · [Web source and protocol](web/README.md)

## Install

Download the [CrossPad firmware and checksums](https://github.com/Grippy98/CrossPad/releases) and [verify the files](T-Dongle-S3.md#verify-the-download). Use the **standard 16 MB T-Dongle-S3 with a 160 × 80 display**. These images target that board only.

| Installation | Image | Address |
|---|---|---|
| [First install or full reinstall](T-Dongle-S3.md#first-install-or-full-reinstall) | `CrossPad-T-Dongle-S3.bin` | `0x0` |
| [Update a matching three-slot installation](T-Dongle-S3.md#updating-an-existing-three-mode-bridge) | `CrossPad-T-Dongle-S3-apps.bin` | `0x10000` |

**A full installation clears saved pairings and settings.** Before using the update image, verify the existing partition table as described in the [installation guide](T-Dongle-S3.md#updating-an-existing-three-mode-bridge).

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

On a standard T-Dongle-S3, macOS detected all three USB modes and a paired Xbox controller sent input in HID mode. Some wireless reports were missed. Physical Nintendo pairing, mixed gameplay, Switch 2 console recognition and Windows game compatibility still need hardware testing. See [what was verified](T-Dongle-S3.md#what-was-verified).

## Credits

CrossPad builds on [hiuih’s T-Embed Xbox Wireless Bridge](https://github.com/hiuih/tembed-xbox-wireless-bridge), [xone](https://github.com/medusalix/xone) and [xow](https://github.com/medusalix/xow). The [original board guide](docs/upstream-README.md) and [Xbox Wireless protocol notes](docs/PROTOCOL.md) are preserved for reference. See the [Switch 2 sources and licenses](third_party/Switch2/README.md) for PadBridge-S3, PicoSwitch2 and the Bluetooth LE references.

CrossPad is an independent project unaffiliated with Microsoft, Nintendo or LILYGO.
