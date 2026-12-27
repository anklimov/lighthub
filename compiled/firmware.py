"""Copy or verify the stock PlatformIO firmware set from a completed build."""

import argparse
import hashlib
from pathlib import Path


HERE = Path(__file__).resolve().parent
BIN = ("due", "lighthub21", "esp32-wifi", "esp32c3-wifi", "esp8266-wifi",
       "m5stack", "stm32", "stm32-enc2860", "stm32-noip")
HEX = ("mega2560", "mega2560-5100", "controllino", "nrf52840")
BOTH = ("mega2560-optiboot", "mega2560slim")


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
