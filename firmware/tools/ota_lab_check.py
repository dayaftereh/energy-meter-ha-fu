#!/usr/bin/env python3
"""Offline OTA image/layout preflight. Does NOT upload, sign, or flash anything."""
import argparse
import hashlib
import json
from pathlib import Path
import sys

FLASH_BYTES = 16 * 1024 * 1024
CONFIG_BANK_0 = FLASH_BYTES - 8192
CONFIG_BANK_1 = FLASH_BYTES - 4096
OTA_FS_BYTES = 2 * 1024 * 1024
# Arduino-Pico OTA uses a temporary filesystem-staged update, not in-place streaming.
# Reserve 128 KiB for FS metadata/journal and cap the staged file below this.
OTA_STAGE_MAX_BYTES = OTA_FS_BYTES - 128 * 1024
# A dedicated firmware source version is provided by the release manifest.
BOARD_FAMILY = "energy-meter-ha-fu/rp2040-w5500"

def validate_file(image: Path, manifest: dict) -> dict:
    if manifest.get("board") != BOARD_FAMILY:
        raise ValueError("wrong hardware board")
    if manifest.get("format") != "arduino-pico-bin":
        raise ValueError("unsupported format (OTA must stage .bin, not .uf2)")
    if image.suffix.lower() != ".bin":
        raise ValueError("expected .bin image, not UF2 or raw ZIP")
    n = image.stat().st_size
    if n < 16 * 1024 or n > OTA_STAGE_MAX_BYTES:
        raise ValueError(f"image size {n} out of OTA staging range")
    if n >= CONFIG_BANK_0:
        raise ValueError("image would overlap dual config flash")
    wanted = manifest.get("sha256", "")
    if not isinstance(wanted, str) or len(wanted) != 64:
        raise ValueError("SHA256 missing or malformed")
    digest = hashlib.sha256(image.read_bytes()).hexdigest()
    if digest.lower() != wanted.lower():
        raise ValueError("SHA256 mismatch (truncated/tampered file)")
    if not manifest.get("version") or not isinstance(manifest["version"], str):
        raise ValueError("missing version")
    return {"ok": True, "size": n, "sha256": digest, "board": BOARD_FAMILY,
            "version": manifest["version"], "stage_capacity": OTA_STAGE_MAX_BYTES,
            "config_bank0": CONFIG_BANK_0, "config_bank1": CONFIG_BANK_1,
            "warning": "Offline integrity ONLY. Device must separately verify signed image before OTA activation."}

def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("manifest", type=Path)
    args = parser.parse_args(argv)
    try:
        result = validate_file(args.binary, json.loads(args.manifest.read_text("utf-8")))
        print(json.dumps(result, indent=2))
    except (OSError, ValueError, json.JSONDecodeError) as exc:
        print(f"OTA_PREFLIGHT_REJECT: {exc}", file=sys.stderr)
        return 2
    return 0

if __name__ == "__main__":
    sys.exit(main())
