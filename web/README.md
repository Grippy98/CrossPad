# CrossPad configurator

[Open CrossPad](https://grippy98.github.io/CrossPad/) in desktop Chrome or Edge. This static React app uses [Web Serial](https://developer.chrome.com/docs/capabilities/serial) over HTTPS or localhost. Close other programs and tabs using the dongle. You can inspect the controller layouts without connecting USB.

## Pair and configure

Use firmware **v0.2.0-beta.1 or later** in **USB HID** mode. Choose **Pair controller** from any tab. If disconnected, pick **CrossPad** (`303A:4010`) in the browser. After verifying the device, the app reads the current player list and starts a 60-second pairing window. Hold **Pair** on Xbox or, with Mixed or BLE-only input enabled, hold **SYNC** on a Switch 2 Pro Controller or each Joy-Con 2 separately. Watch for the player number and controller name. **Stop pairing** closes the window early.

Choose **Connect USB** to [test or configure](../T-Dongle-S3.md#web-configurator) without starting pairing. **Device settings** shows the installed version and supported modes. Only USB HID exposes the configuration port. On development firmware, **BLE only** keeps Switch 2 input active and stops Xbox Wireless.

For the original Nintendo Switch, **Switch (wired)** sends one gamepad over USB. **Switch Dual** is an experimental output that presents two wired gamepads. It appears in preview and on firmware that reports support. Switch Dual has not been verified on a console. Original Switch controllers cannot pair wirelessly with this board. Tap BOOT with the screen lit to cycle back to USB HID.

## Flash firmware

Choose **Flash firmware** from any tab. The installer uses [Espressif’s esptool-js](https://github.com/espressif/esptool-js) and a separate bootloader port. Use only the standard 16 MB LILYGO T-Dongle-S3 with the 160 × 80 display.

1. If connected to the configurator, save any mapping changes and choose **Restart in bootloader**. Alternatively, hold **BOOT for 10 seconds** in any running CrossPad mode, including Switch 2 Pro, until the display goes dark. For first install or recovery, hold BOOT while plugging in the dongle, then release.
2. Click **Select bootloader port** and choose **Espressif USB JTAG/serial** (`303A:1001`). The installer checks the release files, chip, protection flags, flash capacity and partition table. Confirm the board model yourself before writing.
3. **Update applications → Install update** preserves settings and pairings and requires a matching partition table. For a new board or intentional reset, **Full install → Erase settings and install** replaces the firmware and **clears settings and pairings**. Tick the confirmation box for the selected option before starting.
4. Keep the tab open and dongle plugged in until **Firmware installed and verified** appears. Choose **Done** and reconnect the dongle with BOOT released. See the [installation guide](../T-Dongle-S3.md#flash-firmware-in-the-browser) for recovery and mode selection.

## Development

Use Node.js 24 and npm in this directory.

```sh
npm ci
npm run firmware
npm test
npm run dev
```

Open the localhost URL in desktop Chrome. For a production check run `npm run build` and `npm run preview`. The static output in `dist/` uses relative assets. [GitHub Actions](../.github/workflows/pages.yml) builds, tests and deploys changes to this directory from main.

**Stage firmware before testing a fresh checkout.** Both `npm run dev` and `npm run build` stage it automatically. `npm test` reads the staged files directly. The [installer tests](test/flash.test.js) exercise the actual esptool-js package against a simulated serial device. They cover update and full writes, preservation of settings, rejected boards and files, interrupted sessions and corruption detected after writing. Other tests cover the configuration protocol, port cleanup, pairing, mapping and shoulder controls. No dongle is needed.

### Firmware staging and versions

- [The release manifest](src/release.js) pins the installer to [v0.2.0-beta.1](https://github.com/Grippy98/CrossPad/releases/tag/v0.2.0-beta.1) with byte lengths and SHA-256 hashes for all three files. The installer links to that release and includes its version in the firmware request URL. The installed firmware reports its own `CROSSPAD_VERSION` from [config.h](../src/config.h) in the HID handshake. The development source is stamped `0.2.0-beta.3-dev` and has not been released.
- [The staging script](scripts/stage-firmware.mjs) checks `dist/tdongle-s3/` and the local `web/public/firmware/` cache for files matching the pinned release. Otherwise it downloads the published files from GitHub. CI always uses the published files.
- Staging validates all three sizes and hashes, checks the embedded table at `0x8000`, the three app tags and the HID version stamp, then writes the full image and table to `public/firmware/`. Both staging and the browser derive the update from the full image starting at `0x10000`. The browser checks the downloaded image and both regions again before opening the flash port.

The Xbox Series, Switch 2 Pro and Joy-Con 2 illustrations are interactive SVG components. The Nintendo layouts reference the [Switch 2 Pro Controller](https://www.nintendo.com/jp/hardware/switch2/accessories/index.html) and [Joy-Con 2](https://www.nintendo.com/jp/hardware/switch2/accessories/joyCon.html) product views. No product photos are loaded. Inter is distributed under the [SIL Open Font License](public/Inter-LICENSE.txt).

## USB protocol

The configurator reads the protocol version from `@H`. Version 1 supports Xbox only and Mixed input with HID, XInput and Switch 2 Pro output. Version 2 adds BLE only, wired output for the original Switch and live input changes. Both versions use the same field order.

[Web Serial](https://developer.chrome.com/docs/capabilities/serial) opens VID 303A, PID 4010 at 115200 baud. Send one ASCII request at a time, with LF after each line. Ignore other console output. A compatible device must reply to `@H` before the client sends any other request. This matters because older bridges interpret individual bytes as commands. On a timeout close the port to avoid misattributing a late reply.

| Request | Response |
| --- | --- |
| `@H` | `@H,protocol,version,input,ble,savedXbox,savedNintendo,slots,map` |
| `@C` | `@C,outputCount` on protocol 2. A count of 5 includes Switch Dual. |
| `@T1` | `@T,player,readyMask,pairSeconds,kind,rssi,battery,rate,buttons,lx,ly,rx,ry,lt,rt` for player 1 |
| `@P1` or `@P0` | `@P,OK` after opening or cancelling pairing |
| `@V12` | `@V,OK` requests player 1 motor 2 for 550 ms. Motors 0–3 are left grip, right grip, left trigger and right trigger. |
| `@MABCDEFGHIJKLMNOP` | `@M,OK` after saving the 16 assignments. This example restores defaults. |
| `@S10` | First digit selects Xbox only (0), Mixed (1) or BLE only (2). Second selects HID (0), XInput (1), Switch 2 Pro (2), Switch (wired) (3) or Switch Dual (4). |

On protocol 2, send `@C` once after the initial `@H` and keep the output count for the connection. Older protocol 2 firmware replies `@E,Invalid request` to `@C`, which means four outputs. Other errors and timeouts fail the connection. Protocol 1 has three outputs and skips `@C`.

With protocol 2 and HID selected, `@S,LIVE` means the change took effect. Keep the port open and request `@H` again. An `@S,OK` response means the client should close the port. Protocol 1 reboots the dongle. Protocol 2 reconnects USB in the selected output mode.

Errors use `@E,message`. Players are 1–8. Bit zero of readyMask means player 1. Kind is absent (−1), Xbox (0), Pro (1), left (2) or right (3). RSSI is in dBm with zero for unavailable. Battery is 0–3 or −1 if unknown. Rate counts input reports in the last sample of about one second. Axes are signed 16-bit with positive Y up. Triggers are 0–1023. Requests sample the current state. Very brief presses between samples can be missed.

**Restart in bootloader** uses a separate console command after a verified `@H` response. The client sends the single byte `B` without LF, waits for `rebooting into bootloader...` and releases the configuration port. Selecting the new bootloader port requires another user click.

The 16 raw button bits and profile entries use the same Xbox-position order, least significant first. A, B, X, Y, LB, RB, View, Menu, L3, R3, Up, Down, Left, Right, Guide, Share. In the stored assignment string, A through P encode those 16 destinations in order and Q disables an input. All source bits apply simultaneously. For example, the A/B shortcut exchanges the first two assignments. The firmware translates this shared map on the way to USB and leaves the physical sample intact.
