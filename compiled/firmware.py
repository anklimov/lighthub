"""Copy or verify the stock PlatformIO firmware set from a completed build."""

import argparse
import hashlib
import struct
import zlib
from pathlib import Path


HERE = Path(__file__).resolve().parent
CAN_OTA = "stm32-noip-canota"
LHFW = {CAN_OTA + "-light": 107520, CAN_OTA + "-full": 490496}
BIN = ("due", "lighthub21", "esp32-wifi", "esp32c3-wifi", "esp8266-wifi",
       "m5stack", "stm32", "stm32-enc2860", "stm32-noip", CAN_OTA, *LHFW)
HEX = ("mega2560", "mega2560-5100", "controllino", "nrf52840")
BOTH = ("mega2560-optiboot", "mega2560slim")


def check_package(target, package, image):
    # Check that the supplied package belongs to this build. The release
    # signer and Studio verify the signature against the bootloader's key.
    address = 0x08003400
    if not 8 <= len(image) <= LHFW[target] or package[:4] != b"LHFW" or \
            package[16:28] != struct.pack("<III", address, len(image), 1024) or \
            package[28:60] != hashlib.sha256(image).digest():
        raise SystemExit(f"Wrong LHFW manifest or image size: {target}")
    pos = 160
    for offset in range(0, len(image), 1024):
        page = image[offset:offset+1024]
        record = struct.pack("<I", zlib.crc32(page)) + page
        if package[pos:pos+len(record)] != record:
            raise SystemExit(f"Bad LHFW page at offset {offset}: {target}")
        pos += len(record)
    if pos != len(package):
        raise SystemExit(f"Unexpected LHFW length: {target}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=["update", "check"])
    parser.add_argument("--build-dir", type=Path, default=HERE.parent / ".pio/build")
    args = parser.parse_args()

    # Read the complete set first so a missing build cannot leave a mixed release.
    images = {}
    for ext, targets in (("bin", BIN + BOTH), ("hex", HEX + BOTH)):
        for target in targets:
            folder = "Mega2560-optiboot" if target == "mega2560-optiboot" else target
            name = f"firmware.{ext}"
            src = args.build_dir / target / name
            data = src.read_bytes()
            if not data:
                raise SystemExit(f"Empty firmware: {src}")
            images[f"{folder}/{name}"] = data

    for target in LHFW:
        path = f"{target}/firmware.lhfw"
        src = args.build_dir / path
        if args.action == "check" and not src.exists():
            src = HERE / path
        if not src.is_file():
            raise SystemExit(f"Missing signed application: {src}")
        images[path] = src.read_bytes()
        check_package(target, images[path], images[f"{target}/firmware.bin"])

    sums = "".join(f"{hashlib.sha256(data).hexdigest()}  {path}\n"
                   for path, data in sorted(images.items()))
    images["SHA256SUMS"] = sums.encode("ascii")
    for path, data in images.items():
        dest = HERE / path
        if args.action == "check":
            if not dest.is_file() or dest.read_bytes() != data:
                raise SystemExit(f"Missing or different: {dest}")
        else:
            dest.parent.mkdir(exist_ok=True)
            dest.write_bytes(data)
    print(f"{args.action}: {len(images) - 1} images and SHA256SUMS")


if __name__ == "__main__":
    main()
