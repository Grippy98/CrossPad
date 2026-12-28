"""Package CrossPad for T-Dongle-S3 first install (0x0) and same-layout update (0x10000)."""

import hashlib
import os
from pathlib import Path
import struct
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / ".pio" / "build"
DIST = ROOT / "dist" / "tdongle-s3"
CORE = Path(os.getenv("PLATFORMIO_CORE_DIR", Path.home() / ".platformio"))
PACKAGES = Path(os.getenv("PLATFORMIO_PACKAGES_DIR", CORE / "packages"))
OTA = PACKAGES / "framework-arduinoespressif32/tools/partitions/boot_app0.bin"
SLOT_SIZE = 0x300000
# Build, mode tag, flash offset in OTA partition order
SLOTS = (
    ("tdongle_s3", "HID", 0x10000),
    ("tdongle_s3_xinput", "XINPUT", 0x310000),
    ("tdongle_s3_switch2", "SWITCH2", 0x610000),
)


def check_image(path, mode=None):
    image = path.read_bytes()
    # PlatformIO creates a DIO header for the ROM. The bootloader enables QIO.
    # 0x4f = 16 MB at 80 MHz. The ESP32-S3 chip ID is 9.
    if (len(image) < 56 or image[0] != 0xE9 or image[2:4] != b"\x02\x4f"
            or image[12:14] != b"\x09\x00" or image[23] != 1
            or hashlib.sha256(image[:-32]).digest() != image[-32:]):
        raise ValueError(f"Invalid ESP32-S3 image, flash settings or digest in {path}")
    # The mode tag immediately follows esp_app_desc_t in each app's first segment.
    if mode and not image.startswith(f"TD-S3:XBOX:1:{mode}\0".encode("ascii"), 0x120):
        raise ValueError(f"Wrong or missing {mode} firmware tag in {path}")
    return image


def check_layout(data):
    # Each binary partition entry is 32 bytes, keyed by (type, subtype).
    parts = {}
    for i in range(0, len(data) - 31, 32):
        magic, kind, subtype, start, size = struct.unpack_from("<HBBII", data, i)
        if magic != 0x50AA:
            break
        parts[kind, subtype] = (start, size)
    if len(data) > 0x1000 or parts.get((1, 0)) != (0xE000, 0x2000):
        raise ValueError("Expected OTA data at 0xe000")
    for index, (_, mode, offset) in enumerate(SLOTS):
        if parts.get((0, 0x10 + index)) != (offset, SLOT_SIZE):
            raise ValueError(f"Expected {mode} in ota_{index} at {offset:#x}, size {SLOT_SIZE:#x}")


def package(output):
    first = BUILD / SLOTS[0][0]
    boot, table = first / "bootloader.bin", first / "partitions.bin"
    boot_data, table_data = check_image(boot), table.read_bytes()
    check_layout(table_data)
    # Arduino's initial OTA sequence 1 selects HID. Switching changes OTA data only.
    ota_data = OTA.read_bytes()
    if len(boot_data) > 0x8000 or len(ota_data) != 0x2000 or ota_data[:4] != b"\x01\0\0\0":
        raise ValueError("Unexpected bootloader size or initial OTA data")

    images = [(0, boot, boot_data), (0x8000, table, table_data), (0xE000, OTA, ota_data)]
    for env, mode, offset in SLOTS:
        build = BUILD / env
        if (boot_data != (build / boot.name).read_bytes()
                or table_data != (build / table.name).read_bytes()):
            raise ValueError(f"Mismatched bootloader or partition table for {env}")
        app = build / "firmware.bin"
        data = check_image(app, mode)
        if len(data) > SLOT_SIZE:
            raise ValueError(f"{mode} firmware exceeds its OTA slot")
        images.append((offset, app, data))

    args = [arg for offset, path, _ in images for arg in (hex(offset), str(path))]
    subprocess.run(["esptool", "--chip", "esp32s3", "merge-bin", "-o", str(output),
                    "--flash-mode", "dio", "--flash-freq", "80m", "--flash-size", "16MB",
                    *args], check=True)
    # Check every byte, including erased gaps and the end of the last image.
    last_offset, _, last_data = images[-1]
    expected = bytearray(b"\xff") * (last_offset + len(last_data))
    for offset, _, data in images:
        expected[offset:offset + len(data)] = data
    if output.read_bytes() != expected:
        raise ValueError("Merged image differs from the verified inputs or padding")
    # Only use this slice on a device with the same partition table. It begins
    # at ota_0, leaving the bootloader, partition table, NVS and otadata intact.
    apps_output = output.with_name(f"{output.stem}-apps.bin")
    apps = memoryview(expected)[SLOTS[0][2]:]
    apps_output.write_bytes(apps)
    if apps_output.read_bytes() != apps:
        raise ValueError("Application update differs from the verified image")
    return (f"{hashlib.sha256(expected).hexdigest()}  {output.name}\n"
            f"{hashlib.sha256(apps).hexdigest()}  {apps_output.name}\n")


def main():
    DIST.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=DIST) as tmp:
        staging = Path(tmp)
        sums = package(staging / "CrossPad-T-Dongle-S3.bin")
        table = (BUILD / SLOTS[0][0] / "partitions.bin").read_bytes()
        (staging / "partitions.bin").write_bytes(table)
        sums += f"{hashlib.sha256(table).hexdigest()}  partitions.bin\n"
        (staging / "SHA256SUMS").write_bytes(sums.encode("ascii"))
        for path in staging.iterdir():
            path.replace(DIST / path.name)
        print(sums, end="")


if __name__ == "__main__":
    main()
