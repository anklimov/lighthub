"""Pinned, unmodified verification libraries used by the LightSpot application."""
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[2]
BUILD = ROOT / ".pio" / "lhcrypto"
ECC = BUILD / "micro-ecc"
TC = BUILD / "tinycrypt" / "lib"
DEFINES = [
    "uECC_SUPPORTS_secp160r1=0", "uECC_SUPPORTS_secp192r1=0",
    "uECC_SUPPORTS_secp224r1=0", "uECC_SUPPORTS_secp256k1=0",
    "uECC_PLATFORM=0", "uECC_WORD_SIZE=4", "uECC_OPTIMIZATION_LEVEL=1",
]


def fetch():
    BUILD.mkdir(parents=True, exist_ok=True)
    for repo, rev in [
        ("kmackay/micro-ecc", "13d27b5c093ff99246b87bad0b4e496afcd5fa41"),
        ("intel/tinycrypt", "cf24c907a61c01bc2c4e1ee0ae24457c27a840a2"),
    ]:
        path = BUILD / repo.split("/")[1]
        git = ["git", "-C", str(path)]
        if not path.exists():
            subprocess.run(["git", "init", "-q", str(path)], check=True)
            subprocess.run(git + ["fetch", "-q", "--depth=1", f"https://github.com/{repo}.git", rev], check=True)
            subprocess.run(git + ["checkout", "-q", "--detach", rev], check=True)
        if subprocess.check_output(git + ["rev-parse", "HEAD"], text=True).strip() != rev:
            raise RuntimeError(f"Unexpected revision: {path}")
        subprocess.run(git + ["diff", "--quiet", "HEAD"], check=True)
