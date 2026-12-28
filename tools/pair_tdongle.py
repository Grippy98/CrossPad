"""Pair a controller with CrossPad in USB HID mode. Requires pyserial."""

import argparse
import re
import time

import serial
from serial.tools.list_ports import comports

PRODUCT_NAMES = ("CrossPad", "Xbox Wireless Bridge")


def status(link):
    link.write(b"s")
    time.sleep(0.25)
    return link.read(link.in_waiting).decode("utf-8", "replace")


def pair(link):
    time.sleep(0.2)
    info = status(link)
    state = re.search(r"== ch\d+ (?:scan|hold) pairing=([01]) known=(\d+)", info)
    if not state:
        raise SystemExit("No CrossPad status. Check that HID mode is active and close other serial monitors.")
    if state[1] == "0":
        link.write(b"p")
        if "pairing=1" not in status(link):
            raise SystemExit("CrossPad did not confirm a pairing window.")
    mixed = "input=mixed ble=1" in info
    print("Pairing is open. Hold Pair on the Xbox controller until the Xbox light flashes quickly.", flush=True)
    if mixed:
        print("For a Switch 2 Pro Controller or Joy-Con 2, hold SYNC until the player lights cycle.", flush=True)
    original = {int(n) for n in re.findall(r"pad(\d+) stage=3", info)}
    for _ in range(65):
        time.sleep(0.75)
        info = status(link)
        for slot, count in re.findall(r"pad(\d+) stage=3 rssi=-?\d+ in=(\d+)", info):
            if int(slot) not in original:
                print(f"CrossPad connected the controller on slot {int(slot) + 1} and received {count} input reports.")
                if mixed:
                    print("You can add more controllers during the countdown. Hold BOOT for 1.5 s to close it.")
                return
        if "pairing=0" in info and "stage=1" not in info and "stage=2" not in info:
            break
    raise SystemExit("No new controller reached the ready state. Retry with the controller close to the dongle.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", help="Select a CrossPad serial port when several dongles are attached")
    args = parser.parse_args()
    ports = [p.device for p in comports() if (p.vid, p.pid) == (0x303A, 0x4010)
             and (args.port == p.device if args.port else p.product in PRODUCT_NAMES)]
    if len(ports) != 1:
        parser.error("Select USB HID on one dongle or specify its port using --port.")
    try:
        with serial.Serial(ports[0], 115200, timeout=0.5) as link:
            pair(link)
    except (OSError, serial.SerialException) as err:
        raise SystemExit(f"CrossPad connection interrupted. {err}") from err


if __name__ == "__main__":
    main()
