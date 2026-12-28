# CrossPad configurator

[Use the hosted app](https://grippy98.github.io/CrossPad/) or [read the setup guide](../T-Dongle-S3.md#web-configurator). This is a static React app. Firmware 0.2.0-beta.1 or later provides the configuration protocol on the USB HID profile's CDC port. The page opens a port only when the user chooses Connect USB. Try demo has its own in-memory state.

## Development

Use Node.js 24 and npm in this directory.

```sh
npm ci
npm test
npm run dev
```

Open the localhost URL in desktop Chrome. For a production check run `npm run build` and `npm run preview`. The static output in `dist/` uses relative assets. [GitHub Actions](../.github/workflows/pages.yml) checks and deploys changes to this directory from main.

The Xbox Series, Switch 2 Pro and Joy-Con 2 illustrations are interactive SVG components. The Nintendo layouts reference the [Switch 2 Pro Controller](https://www.nintendo.com/jp/hardware/switch2/accessories/index.html) and [Joy-Con 2](https://www.nintendo.com/jp/hardware/switch2/accessories/joyCon.html) product views. No product photos are loaded. Inter is distributed under the [SIL Open Font License](public/Inter-LICENSE.txt).

## USB protocol v1

[Web Serial](https://developer.chrome.com/docs/capabilities/serial) opens VID 303A, PID 4010 at 115200 baud. Send one ASCII request at a time, with LF after each line. Ignore other console output. A compatible device must reply to `@H` before the client sends any other request. This matters because older bridges interpret individual bytes as commands. On a timeout close the port to avoid misattributing a late reply.

| Request | Response |
| --- | --- |
| `@H` | `@H,1,version,mixed,ble,savedXbox,savedNintendo,slots,map` |
| `@T1` | `@T,player,readyMask,pairSeconds,kind,rssi,battery,rate,buttons,lx,ly,rx,ry,lt,rt` for player 1 |
| `@P1` or `@P0` | `@P,OK` after opening or cancelling pairing |
| `@V12` | `@V,OK` requests player 1 motor 2 for 550 ms. Motors 0–3 are left grip, right grip, left trigger and right trigger. |
| `@MABCDEFGHIJKLMNOP` | `@M,OK` after saving the 16 assignments. This example restores defaults. |
| `@S10` | `@S,OK` then restart. First digit selects Xbox only (0) or Mixed (1). Second selects HID (0), XInput (1) or Switch 2 Pro (2). |

Errors use `@E,message`. Players are 1–8. Bit zero of readyMask means player 1. Kind is absent (−1), Xbox (0), Pro (1), left (2) or right (3). RSSI is in dBm with zero for unavailable. Battery is 0–3 or −1 if unknown. Rate counts input reports in the last sample of about one second. Axes are signed 16-bit with positive Y up. Triggers are 0–1023. Requests sample the current state. Very brief presses between samples can be missed.

The 16 raw button bits and profile entries use the same Xbox-position order, least significant first. A, B, X, Y, LB, RB, View, Menu, L3, R3, Up, Down, Left, Right, Guide, Share. In the stored assignment string, A through P encode those 16 destinations in order and Q disables an input. All source bits apply simultaneously. For example, the A/B shortcut exchanges the first two assignments. The firmware translates this shared map on the way to USB and leaves the physical sample intact.
