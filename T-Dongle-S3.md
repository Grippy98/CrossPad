# CrossPad for LILYGO T-Dongle-S3

[Web installer](#flash-firmware-in-the-browser) · [Configurator](#web-configurator) · [Controls](#start-playing) · [USB modes](#usb-modes) · [Manual install](#verify-the-download) · [Build and test](#build-and-test)

In **Mixed** mode, CrossPad receives Xbox One and Xbox Series controllers over native Xbox Wireless and scans for Switch 2 Pro Controllers and individual Joy-Con 2 controllers over Bluetooth LE. Both radios share one antenna. **Nintendo input and mixed multiplayer are experimental.** Joy-Con 2 pairing can complete without a usable input stream. See [test results](#what-was-verified).

**USB output** determines how the host sees CrossPad. USB HID and Windows XInput support multiple players. On this branch, **Switch Dual** also exposes two wired gamepads to the original Switch dock. Console recognition is unverified.

The web installer serves [v0.2.0-beta.1](https://github.com/Grippy98/CrossPad/releases/tag/v0.2.0-beta.1). It restarts when you change modes. For Switch Dual, [build this branch](#build-and-test) and use the [application update](#updating-an-existing-three-mode-bridge) on a matching CrossPad installation.

This build targets the [standard 16 MB T-Dongle-S3](https://github.com/Xinyuan-LilyGO/T-Dongle-S3/blob/main/docs/en/t-dongle-s3/REAMDE.MD) with the 160 × 80 ST7735 display. The Plus, Dual, 4 MB and T-Embed boards are outside the tested configuration.

## Flash firmware in the browser

Open the [CrossPad configurator](https://grippy98.github.io/CrossPad/) directly in desktop Chrome or Edge. Close serial monitors, pairing helpers and other tabs using the dongle. Choose **Flash firmware** on any tab. The version beside **LILYGO T-Dongle-S3** is the release the site will install. Click it for release notes.

1. Enter the bootloader using the option that matches your setup.
   - **Connected through USB HID** — Save any pending mapping changes before restarting. Choose **Restart in bootloader**. The configurator releases the CrossPad serial port.
   - **Running CrossPad in any mode**, including XInput or Switch 2 Pro — Hold **BOOT continuously for 10 seconds**. Keep holding past the pairing and input prompts. Release when the display goes dark. You can skip **Connect USB**.
   - **New board or recovery** — Hold BOOT while plugging in the dongle, then release it. The display stays dark.
2. Choose **Select bootloader port** and pick **Espressif USB JTAG/serial** (`303A:1001`). This is a separate port from the CrossPad configuration port. If it is missing, repeat the new-board procedure and reopen the picker.
3. Wait for **ESP32-S3 · 16 MB detected**. Check the physical board model yourself. Other boards can have the same chip and capacity.
4. Select the installation type and tick the confirmation box.
   - **Update applications → Install update** writes all three apps and preserves pairings, the saved USB and input modes, and button mappings. The site enables this option only when the installed partition table matches CrossPad exactly.
   - **Full install → Erase settings and install** replaces the firmware and **clears saved pairings and settings**. Use this for a new board or an intentional reset. If you expected an update and it is unavailable, close the installer to keep the current data.
5. Leave the dongle plugged in and the tab open until **Firmware installed and verified** appears. Verification continues after 100% write progress. Choose **Done**, then unplug and reconnect with **BOOT released**. An update starts in the saved USB mode. A full install starts in USB HID with Mixed input.

The site checks the downloaded image, embedded partition table and application region against the release sizes and SHA-256 hashes. It uses [Espressif’s esptool-js](https://github.com/espressif/esptool-js) to inspect the chip, reject protected boards, check flash capacity, read the partition table and verify the written data. If writing is interrupted, use the recovery procedure in step 1 and start again. [Manual installation with esptool](#verify-the-download) is also available.

## Web configurator

1. [Install or update CrossPad](#flash-firmware-in-the-browser) to **v0.2.0-beta.1 or later**. Plug in the dongle and tap BOOT with the display lit until **USB HID** appears. Only this mode provides the configuration port. Close serial monitors and the pairing helper.
2. Open the [CrossPad configurator](https://grippy98.github.io/CrossPad/) in desktop Chrome or Edge. Choose **Pair controller** from any tab to begin pairing, or **Connect USB** to configure without starting pairing. If disconnected, select **CrossPad** (`303A:4010`) in the [Web Serial](https://developer.chrome.com/docs/capabilities/serial) picker. The page verifies the dongle before sending pairing commands. Controller data and settings stay on your computer and dongle.
3. **Pair controller** opens a 60-second window. Hold **Pair** on Xbox until its light flashes quickly. For Switch 2 controllers, choose **Mixed** or **BLE only** and check **Bluetooth LE** in **Device settings**, then hold **SYNC** until the player lights cycle. Pair each Joy-Con 2 separately. The page shows the remaining time and reports each new controller’s name and player number. **Controller test** selects the new player. Choose **Stop pairing** to close the window early.
4. **Controller test** lets you select the player and see physical buttons, sticks, triggers, battery, signal and input reports per second. LB and RB light independently of LT and RT. Trigger bars show how far each trigger is pressed. Select a motor to pulse an Xbox grip or trigger for about half a second. In the Joy-Con 2 pair view the other half appears beside the selected player. Each remains a separate gamepad. The numerical readings follow the selected player.
5. **Button mapping** lets you click a control or choose an assignment from the list. **Swap A/B** exchanges the first two assignments. Press it again to undo. **Reset to default** prepares the original layout. **Save mapping** writes the shared layout and checks it by reading it back. Changes take effect immediately and survive restart.
6. **Device settings** shows the installed firmware, saved controllers and available modes. **Apply input mode** keeps the serial connection open on the development firmware. **Apply modes** changes USB output and closes the port. Tap BOOT until USB HID returns, then reconnect to configure again.

The map applies to **all controllers and USB outputs**. It changes the 16 digital buttons, including stick clicks, D-pad and Guide. Sticks and triggers retain their analog values. Nintendo labels show the corresponding Xbox position in parentheses. Nintendo outputs translate Xbox button positions to Nintendo positions. XInput has no Share output. The Nintendo C button is shown for orientation only.

**Disconnect** releases the serial port for another app. Closing the tab or window, refreshing or navigating away also initiates release. Switching tabs and minimizing the browser keep the connection active. A browser may remember permission for this site even after the port is closed.

Without a controller connected, use the preview selector to inspect the layouts. Live readings require a connected controller. If the serial picker does not appear, cancel and open the page directly in desktop Chrome. The original v0.1.0-beta.1 firmware cannot answer the configuration handshake. Use **Flash firmware** and the physical BOOT button to update it. See [local setup and the protocol](web/README.md).

## Start playing

1. Plug in the dongle **with BOOT released**. It starts in the **last saved mode**, even after losing USB power. A fresh installation starts in USB HID with MIXED input.
2. **Tap BOOT while the screen is lit** to cycle through USB HID → XInput → Switch 2 Pro → Switch → Switch Dual → USB HID. The published v0.2.0-beta.1 firmware skips the last two Switch modes. Wait for the selected mode to appear before unplugging.
3. **Hold BOOT for 1.5 seconds and release when the display says “Release now.”** The blue light and countdown indicate a 60-second pairing window. Repeat the hold to cancel.
4. Put each controller in pairing mode near the dongle. You can add several during one countdown in MIXED mode. Allow a few seconds for each to finish connecting.
   - **Xbox** — Hold the small Pair button until the Xbox light flashes quickly.
   - **Switch 2 Pro Controller** — Hold SYNC on the top edge until the player lights cycle.
   - **Joy-Con 2** — Hold SYNC on the inner edge of each half separately until its lights cycle. Hold the controller sideways with the SL and SR buttons on top.
5. Once the countdown ends, check the display for player numbers. Repeat the 1.5-second hold to end the window early. Wake a previously saved controller to reconnect. If a Nintendo controller has since been paired to another host, repeat the SYNC procedure.

On the development firmware, changing USB output briefly disconnects the USB device while the wireless connections stay active. Some games need to be reopened after the change. Changing input keeps the current USB profile. XInput may reconnect USB if the number of players changes.

Hold **BOOT for 5 seconds** and release before 8 seconds to select the next input. The screen shows the next setting before you release. Holding for 10 seconds enters the bootloader.

| Input in BOOT order | Active controllers |
|---|---|
| Mixed | Xbox Wireless and Switch 2 over Bluetooth LE |
| Xbox only | Xbox Wireless. Bluetooth scanning stops. |
| BLE only | Switch 2 Pro and Joy-Con 2. Xbox Wireless stops. Available on `main`. |

Controllers on a disabled radio disconnect. CrossPad keeps their pairings so you can reconnect them when you switch back.

### Mixed play

- The shared player list has eight slots, with up to three Switch 2 BLE connections. These are firmware limits. Hardware testing has not established a reliable maximum. Each Joy-Con 2 is a separate player. For example, one Xbox controller and two Joy-Con 2 halves use three slots.
- On a sideways Joy-Con 2 the stick becomes the left stick, the four main buttons become face buttons, SL and SR are the shoulders, and the outer shoulder and trigger become LT and RT. On the Pro Controller, the face buttons follow their physical locations. The four-level Nintendo battery estimate is approximate.
- Only the [Switch 2 generation uses BLE](https://github.com/ricardoquesada/bluepad32/blob/main/docs/supported_gamepads.md#bluetooth-gamepads-and-their-protocols). Original Switch Joy-Con and Pro Controllers require Bluetooth Classic, which [the ESP32-S3 lacks](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-guides/bt-architecture/overview.html). Motion, mouse mode, HD rumble, C and back buttons are outside this input mapping.
- The dongle listens for new Switch 2 devices only during pairing. It scans less while playing and stops scanning when all remembered Nintendo controllers are connected or the three BLE links are occupied. The radio must share airtime. If Xbox inputs become unreliable, close pairing or use Xbox only.

### Pair from the command line

In USB HID mode, close any serial monitor and run the following from the project directory with Python 3 and pyserial installed.

```sh
python3 tools/pair_tdongle.py
```

The helper recognizes **CrossPad** and the earlier **Xbox Wireless Bridge** USB product name. If you have several dongles connected, specify the serial port with `--port PORT`.

Use the Pair or SYNC steps above. The helper exits after the first new controller connects. In Mixed and BLE-only modes the window stays open until the countdown expires or you cancel it. Use BOOT to pair when USB HID is unavailable.

## Status display

The screen and RGB light turn off after **30 seconds without a button press**. Controller input continues without waking the screen. The first short tap wakes the screen without switching modes. A long press from sleep can still start pairing. The pairing window continues while the screen is off.

![CrossPad waiting, pairing and player screens on a T-Dongle-S3](docs/tdongle/board-previews.svg)

- The top line shows the selected mode and the host USB state. USB OK means the host configured the device. It does not guarantee a game accepted it.
- The count covers all ready controllers. MIXED, XBOX and BLE ONLY show which inputs are active. The saved count includes remembered controllers for that input mode.
- Each row shows the USB player number, approximate wireless input reports per second, signal bars (also dBm in Xbox only) and a four-level battery gauge. A dash in the signal or battery field means the reading is unavailable. A player marked `--` has no USB slot. With more than two controllers, the page changes every three seconds.
- The Xbox radio channel is shown when the data fits on one page. A less negative signal is stronger. The rate counts input packets received from the controller. It is independent of USB polling and end-to-end latency.

## USB modes

| Mode | Intended host | Behavior |
|---|---|---|
| USB HID | macOS, Linux, general gamepad support | On `main`, starts with at least four report IDs. Adding a player beyond the current layout reconnects USB. Hosts may group players into one device. |
| XInput | Windows | Xbox 360-style USB gamepad. Keeps the first player visible when disconnected. Up to four interfaces. Adding or removing players can briefly reconnect USB. Multiplayer is experimental. |
| Switch 2 Pro | Nintendo Switch 2 dock | One wired Pro Controller 2, experimental. |
| Switch (wired) | Original Nintendo Switch dock | One wired USB gamepad, experimental. Available on `main`. |
| Switch Dual | Original Nintendo Switch dock | Two wired USB gamepad interfaces, experimental. Available on `dev/switch-dual`. |

For the original Switch, select **Switch (wired)** in Device settings or tap BOOT until **SWITCH** appears. Plug CrossPad into a USB port on the dock. Open **Controllers → Change Grip/Order** and press **LB + RB** on the connected controller. For a Switch 2 dock, select **Switch 2 Pro** instead.

Each Nintendo output keeps a player assigned until that controller disconnects. Xbox A/B/X/Y map by position to Nintendo B/A/Y/X. Menu and View become + and −. Xbox becomes Home and Share becomes Capture when available. LT and RT act as digital ZL and ZR at about 25% travel. These outputs lack motion and rumble.

Switch 2 Pro output does not implement motion, C, GL/GR, NFC, headset audio or console wake. The Xbox radio can miss input reports. Controller firmware and radio conditions can affect results.

### Test Switch Dual

1. Pair two controllers with CrossPad. For the first test, use two Xbox controllers to keep experimental BLE input out of the test.
2. Tap BOOT until **SWITCH DUAL** appears, or select **Switch Dual** in [this branch’s configurator](web/README.md#development) while connected in USB HID. CrossPad remembers the selection. The public installer still supplies the earlier firmware.
3. Plug CrossPad into the original Switch dock. Open **Controllers → Change Grip/Order**. Press **LB + RB** on each controller separately. Check that two controllers appear on the console and each controls a different player in a local multiplayer game.
4. Disconnect one controller. The other should keep its USB player number and continue responding. Pair or reconnect a controller to fill the open slot.

The dongle exposes both interfaces even with no controllers connected. Each has its own interrupt endpoints and eight-byte reports. Empty slots send neutral input. Additional controllers wait for an opening. **P1** and **P2** on the LCD show the dongle’s assignments. If the console registers only one or neither, use **Switch (wired)** for single-player testing.

## Xbox rumble

HID mode uses one numbered output report per player. The first byte selects the USB player (1–8, within the current layout). Four unsigned bytes follow in this order, with 0 for off and 255 for full strength.

| Byte | Function |
|---|---|
| 0 | HID report ID, equal to the USB player number |
| 1 | Left grip, strong |
| 2 | Right grip, weak |
| 3 | Left impulse trigger |
| 4 | Right impulse trigger |

A report with all four levels zero stops vibration on that player. CrossPad rounds levels to 0–100% and uses [GIP Direct Motor commands](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-gipusb/ee8c5b28-e8da-4cc4-bb48-17781b8371af). It renews 300 ms pulses roughly every 120 ms. A host should refresh a sustained effect before 10 seconds elapse. CrossPad also stops on USB suspend or disconnect. Each pulse expires independently if power or the radio link drops. A player number turns amber on the awake screen while a motor effect is requested.

To test from a computer, select USB HID and check the player number on the display. Run these commands from the project directory in a Python environment.

```sh
python3 -m pip install hidapi
python3 tools/rumble.py --player 1
python3 tools/rumble.py --player 1 --pattern motors
```

The first test pulses both grips twice. The second pulses each grip and then each trigger, left before right. Use `--serial SERIAL` to select among several dongles. HID applications need to send the report above. Browsers and games may only support vibration on recognized controller models. The HID serial console also accepts `v` for a short grip test on all connected Xbox controllers. The `s` command reports USB output counts, radio submissions and errors. These counters alone cannot confirm physical vibration.

Windows XInput supports two grip motors through its normal output packet. No Windows game has been tested. Nintendo USB outputs and Nintendo BLE controllers do not support rumble in this build.

## What was verified

The `0.2.0-beta.4-dev` build passes host tests for input changes, USB detach timing and both original Switch profiles. Tests cover separate reports, a busy endpoint, neutral input on disconnect and player handoff. Live mode changes, radio continuity and console recognition still need hardware testing. The results below are from earlier firmware.

On the development builds following v0.2.0-beta.1, both Joy-Con 2 halves completed enrollment and were remembered alongside an Xbox controller. During reconnection tests the dongle timed out before receiving a usable input report. **Saved Switch 2** counts stored pairings, while **Connected** counts controllers sending usable input. The latest changes to the Bluetooth link and report rate still need testing with the controllers.

The web installer passed both installation paths in a browser with a simulated ESP32-S3. Automated tests check release hashes, hardware rejection, the partition guard, preservation of settings, interrupted sessions and verification of the written image. Physical updates used command-line esptool. A browser flash to a real board remains unverified.

With v0.2.0-beta.1, all three application images verified against the board. The physical dongle retained the Xbox pairing, a swapped A/B layout survived an Xbox-only restart, and the original layout and Mixed mode were restored. The web serial client also passed a live test through a local serial transport, including polling, pairing start and stop, a timed motor command and mapping readback. The public configurator also connected to a real dongle in the in-app browser and displayed live Xbox stick and trigger readings. Standalone Chrome and the updated window-close handling still need end-to-end hardware checks.

On a 16 MB T-Dongle-S3, esptool verified the bootloader, partition table, initial boot data and all three apps after programming. During physical button tests, macOS enumerated USB HID (`303a:4010`), XInput (`045e:028e`) and Switch 2 Pro (`057e:2069`). Switch 2 Pro returned after repeated USB reconnects. In HID mode, one saved Xbox controller reached the ready state. The dongle received input, reported signal and battery levels, and sent USB reports. There were gaps in the radio packets during the short sample.

On macOS, a physical Xbox Wireless controller responded to both grip motors and both impulse triggers in the requested order through numbered HID writes. This observation applies to the tested controller.

The mixed-mode update preserved the HID selection and saved Xbox pairing. After restart the dongle reported BLE enabled, four HID slots, and one Xbox controller ready. During a BLE pairing scan the bridge received 797 Xbox inputs with gaps in the radio sequence. This sample does not measure latency or simultaneous gameplay.

Host tests exercise discovery and filtering of all three Nintendo models, stick calibration, sideways mapping, separate Xbox and Nintendo slots, input timing and disconnect handling. They also cover the button and display logic, including a wake-only tap, the 30-second deadline and timer rollover. Switch 2 tests cover the descriptors, command handling, player selection, buttons, triggers, sticks and neutral input on disconnect. Switch 2 Pro Controller input, simultaneous Xbox and Nintendo gameplay, actual Switch 2 console recognition, Windows game compatibility and end-to-end latency remain unverified.

## Verify the download

Download both firmware images, `partitions.bin` and `SHA256SUMS` from the [same prerelease](https://github.com/Grippy98/CrossPad/releases). In the download directory, run `shasum -a 256 -c SHA256SUMS` on macOS or `sha256sum -c SHA256SUMS` on Linux. Check that all three files pass before flashing. Choose one of the installation methods below.

## Updating an existing three-mode bridge

Use `CrossPad-T-Dongle-S3-apps.bin` at `0x10000` to preserve pairings, the USB selection and settings on a board with the **same three-slot partition layout**. The image includes all three applications.

Hold BOOT for 10 seconds in any CrossPad mode, or hold BOOT while plugging in the dongle. Release it when the ROM serial port appears. Use [esptool 5](https://docs.espressif.com/projects/esptool/en/latest/esp32s3/esptool/basic-commands.html) and replace `PORT` with that port. Use `partitions.bin` from the same prerelease as the update image. For a local build, use the partition table from `.pio/build/tdongle_s3/partitions.bin`.

First check the board and partition table.

```sh
esptool --chip esp32s3 --port PORT --before no-reset --after no-reset flash-id
esptool --chip esp32s3 --port PORT --before no-reset --after no-reset verify-flash 0x8000 partitions.bin
```

**Continue only if the device is a 16 MB ESP32-S3 and the partition table matches.** Run the following from the directory containing the update image.

```sh
esptool --chip esp32s3 --port PORT --before no-reset --after no-reset write-flash --no-compress 0x10000 CrossPad-T-Dongle-S3-apps.bin
esptool --chip esp32s3 --port PORT --before no-reset --after watchdog-reset verify-flash 0x10000 CrossPad-T-Dongle-S3-apps.bin
```

## First install or full reinstall

**A full flash replaces the current firmware and clears saved controller pairings, mode selection and device settings.** Use the combined `CrossPad-T-Dongle-S3.bin` at address `0x0`. The individual PlatformIO binaries are components of that file. A normal PlatformIO upload, a T-Embed Launcher image or the upstream `tools/flash.py` will not install the three-mode layout.

1. Hold BOOT while inserting the dongle. Release it after the ROM serial port appears. The screen stays dark in this mode. Holding BOOT for ten seconds while the bridge runs can also enter the downloader.
2. With [esptool 5](https://docs.espressif.com/projects/esptool/en/latest/esp32s3/esptool/basic-commands.html), replace PORT with the ROM serial port and verify that it reports an ESP32-S3 with 16 MB flash. Run the write command from the directory containing the combined file.

```sh
esptool --chip esp32s3 --port PORT --before no-reset --after no-reset --no-stub flash-id
esptool --chip esp32s3 --port PORT --before no-reset --after no-reset write-flash --no-compress 0x0 CrossPad-T-Dongle-S3.bin
esptool --chip esp32s3 --port PORT --before no-reset --after watchdog-reset verify-flash 0x0 CrossPad-T-Dongle-S3.bin
```

3. If it remains in the bootloader, unplug it and reinsert without pressing BOOT. In HID mode the firmware advertises **CrossPad** and a serial console. The letter `s` prints live status at 115200 baud. Only USB HID offers the serial console.

## Build and test

Run at the source root with PlatformIO Core 6, Python 3 and esptool 5 on PATH. Host tests require a C++ compiler. The screen simulations use the installed PlatformIO graphics library.

```sh
pio run
tools/test_tdongle.sh
tools/test_configurator.sh
tools/test_remap.sh
tools/test_nintendo_input.sh
tools/test_nintendo_protocol.sh
tools/test_mixed.sh
tools/test_usb_rumble.sh
tools/test_switch_wired.sh
python3 tools/test_rumble.py
python3 tools/test_switch2.py
python3 tools/pack_tdongle.py
```

The packer checks the ESP32-S3 image headers and digests, verifies mode tags and offsets, and compares every byte after merging. It writes `CrossPad-T-Dongle-S3.bin`, `CrossPad-T-Dongle-S3-apps.bin`, `partitions.bin` and `SHA256SUMS` under `dist/tdongle-s3/`. The host display checks render simulated screens in `.pio/tdongle-tests/`.

The 3 MiB app slots start at `0x10000`, `0x310000` and `0x610000`. Each contains all five USB profiles. On the first boot after upgrading from an older release, the existing boot slot selects HID, XInput or Switch 2 Pro. Subsequent changes save the output in NVS. The input setting and pairings are stored separately. Switching output detaches USB for 300 ms before reconnecting. The host may take longer to recognize it.

Installing an older release over this build restores that release’s boot-slot selection. Older releases cannot represent BLE only or original Switch output.

For the [web installer tests](web/README.md#development), run `npm ci`, `npm run firmware` and `npm test` in `web/` with Node.js 24. Staging checks the pinned release, including the version reported by the HID application. If the local images differ, staging downloads the published release from GitHub.

## Hardware and sources

- [LILYGO LCD](https://github.com/Xinyuan-LilyGO/T-Dongle-S3/blob/main/examples/lcd/lcd.ino) uses SPI clock 5, MOSI 3, select 4, data/command 2, reset 1 and active-low backlight 38. The display task consumes snapshots separately from controller processing. [APA102](https://github.com/Xinyuan-LilyGO/T-Dongle-S3/blob/main/examples/led/led.ino) uses data 40 and clock 39. BOOT is GPIO0.
- The Xbox Wireless, HID and XInput base is [hiuih’s T-Embed Xbox Wireless Bridge, commit 6ec0420](https://github.com/hiuih/tembed-xbox-wireless-bridge/tree/6ec042085fa60e2e88e849bb5fd97790f99f8b34), based on xone and xow.
- Both original Switch profiles use [GP2040-CE USB descriptors](third_party/Switch/README.md). The [TinyUSB HID class](third_party/TinyUSB/README.md) is built with two interfaces.
- Switch 2 USB support adapts [PadBridge-S3](https://github.com/ghkjgod/PadBridge-S3) and [PicoSwitch2](https://github.com/notsosaelin/PicoSwitch2). See the [attributions and licenses](third_party/Switch2/README.md).
