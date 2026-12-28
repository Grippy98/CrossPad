"""Test one CrossPad player in USB HID mode. Install with python3 -m pip install hidapi."""

import argparse
import re
import time

VID, PID = 0x303A, 0x4010
PRODUCTS = ("CrossPad", "Xbox Wireless Bridge")
STOP = (0, 0, 0, 0)
DUAL = [("both grips", (180, 180, 0, 0))] * 2
MOTORS = [
    ("left grip", (180, 0, 0, 0)),
    ("right grip", (0, 180, 0, 0)),
    ("left trigger", (0, 0, 128, 0)),
    ("right trigger", (0, 0, 0, 128)),
]


def select_path(hid, player, serial):
    paths = {}
    for info in hid.enumerate(VID, PID):
        if (info["vendor_id"], info["product_id"]) != (VID, PID) or info["product_string"] not in PRODUCTS:
            continue
        if serial is not None and info["serial_number"] != serial:
            continue
        # Windows can expose each gamepad collection separately. Other hosts
        # may list one shared path several times, once per report ID.
        path = info["path"]
        collection = re.search(rb"&col([0-9a-f]{2})#", path, re.I)
        if not collection or int(collection[1], 16) == player:
            paths[path] = info["serial_number"] or "(no serial)"
    if not paths:
        raise SystemExit(f"No matching CrossPad. Check USB HID mode, serial and player {player}.")
    if len(paths) > 1:
        raise SystemExit(f"Choose one dongle with --serial or unplug the others. Found {', '.join(paths.values())}.")
    return next(iter(paths))


def run(hid, player, pattern, serial=None):
    path = select_path(hid, player, serial)
    pulses = MOTORS if pattern == "motors" else DUAL
    device = hid.device()

    def submit(levels):
        # Numbered HID output report: player, strong, weak, LT, RT.
        report = bytes((player, *levels))
        if device.write(report) != len(report):
            raise OSError("Incomplete CrossPad HID write")

    try:
        device.open_path(path)
        try:
            for index, (name, levels) in enumerate(pulses, 1):
                if index > 1:
                    submit(STOP)
                    time.sleep(0.6)
                submit(levels)
                print(f"Player {player}, pulse {index} of {len(pulses)} submitted for {name}.", flush=True)
                time.sleep(0.65 if pattern == "motors" else 0.5)
        finally:
            try:
                submit(STOP)
            except OSError:
                submit(STOP)  # Retry a transient failure before closing the handle.
    finally:
        device.close()
    print("Stop submitted. Check what you felt on the controller. USB writes cannot confirm motor movement.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--player", type=int, choices=range(1, 9), default=1, help="HID player number (default 1)")
    parser.add_argument("--pattern", choices=("dual", "motors"), default="dual",
                        help="Pulse both grips twice (default) or each motor separately")
    parser.add_argument("--serial", help="USB serial number when several dongles are attached")
    args = parser.parse_args()
    try:
        import hid
    except ImportError:
        parser.error("Install hidapi with python3 -m pip install hidapi")
    try:
        run(hid, args.player, args.pattern, args.serial)
    except OSError as err:
        raise SystemExit(f"CrossPad HID error. {err}") from err
    except KeyboardInterrupt:
        raise SystemExit("Rumble test interrupted.")


if __name__ == "__main__":
    main()
