#!/usr/bin/env python3
"""Check stable GitHub Releases for signed Energy Meter OTA bundles.

This is a *host-side* update helper (PC or future Home Assistant runner).
The RP2040 must NOT be made to parse GitHub HTTPS or install without signature
verification. Installation always requires explicit --install and the device
checks the embedded RSA-2048 signature. A GitHub release is NOT a valid
trust anchor for unsigned firmware; the signed .ota bundle is.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import sys
import tempfile
import urllib.error
import urllib.request

REPO = "dayaftereh/energy-meter-ha-fu"
API_URL = f"https://api.github.com/repos/{REPO}/releases/latest"
OTA_PATTERN = re.compile(r"^energy-meter-ha-fu-v(\d+\.\d+\.\d+)-ota\.ota$")
VERSION_PATTERN = re.compile(r"^v?(\d+)\.(\d+)\.(\d+)$")


def parse_version(text: str):
    match = VERSION_PATTERN.fullmatch(text)
    if not match:
        raise ValueError(f"Only stable vMAJOR.MINOR.PATCH releases supported: {text!r}")
    return tuple(int(item) for item in match.groups())


def release_asset(release: dict):
    if release.get("draft") or release.get("prerelease"):
        raise ValueError("Not a stable GitHub release")
    tag = release.get("tag_name", "")
    version = parse_version(tag)
    candidates = []
    for asset in release.get("assets", []):
        name = asset.get("name", "")
        match = OTA_PATTERN.fullmatch(name)
        if match and parse_version(match.group(1)) == version:
            url = asset.get("browser_download_url", "")
            if not url.startswith(f"https://github.com/{REPO}/releases/download/"):
                raise ValueError("Unexpected OTA download host or path")
            if not isinstance(asset.get("size"), int) or not (16640 <= asset["size"] <= 1966336):
                raise ValueError("OTA asset size outside firmware staging limits")
            candidates.append(asset)
    if len(candidates) != 1:
        raise ValueError("Release requires exactly one correctly versioned signed .ota asset")
    return tag, version, candidates[0]


def fetch_json(url: str, *, opener=urllib.request.urlopen):
    request = urllib.request.Request(url, headers={
        "Accept": "application/vnd.github+json",
        "User-Agent": "energy-meter-ha-fu-update-check/1.0",
    })
    with opener(request, timeout=12) as response:
        return json.load(response)


def compare_release(release: dict, installed_version: str) -> dict:
    tag, target, asset = release_asset(release)
    current = parse_version(installed_version)
    return {
        "current": "v" + ".".join(map(str, current)),
        "latest": tag,
        "update_available": target > current,
        "up_to_date": target == current,
        "downgrade_blocked": target < current,
        "asset_name": asset["name"],
        "asset_url": asset["browser_download_url"],
        "release_notes": release.get("html_url", ""),
        "sha256_from_release": asset.get("digest"),
        "size": asset["size"],
    }


def download_signed_asset(info: dict, dest: Path):
    # Downloads are only explicitly triggered by --install and still go
    # through RP2040's baked-in RSA signature verification.
    req = urllib.request.Request(info["asset_url"], headers={
        "User-Agent": "energy-meter-ha-fu-update-check/1.0",
    })
    with urllib.request.urlopen(req, timeout=25) as response, dest.open("wb") as stream:
        if not response.url.startswith(f"https://github.com/{REPO}/releases/download/") and not (
            response.url.startswith("https://release-assets.githubusercontent.com/")
            or response.url.startswith("https://objects.githubusercontent.com/")):
            raise ValueError("Unexpected redirect destination")
        digest = hashlib.sha256()
        total = 0
        while True:
            block = response.read(64 * 1024)
            if not block:
                break
            total += len(block)
            if total > 1966336:
                raise ValueError("Download exceeds hard size limit")
            digest.update(block)
            stream.write(block)
    if total != info["size"]:
        raise ValueError("Downloaded file size differs from GitHub Release metadata")
    expected = info.get("sha256_from_release")
    if expected and expected.startswith("sha256:") and digest.hexdigest() != expected[7:].lower():
        raise ValueError("GitHub release asset SHA-256 digest mismatch")
    return digest.hexdigest()


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--current", required=True, help="Installed firmware semantic version, e.g. 1.3.4")
    parser.add_argument("--device-url", help="Gateway LAN URL (required for --install)")
    parser.add_argument("--install", action="store_true", help="Explicitly download and install a NEWER signed release")
    parser.add_argument("--expect-firmware", help="Exact GET /api/v1/info firmware label after upgrade")
    parser.add_argument("--mock-release-json", type=Path, help="Offline test fixture; no GitHub request")
    args = parser.parse_args(argv)
    try:
        try:
            release = (json.loads(args.mock_release_json.read_text("utf-8"))
                       if args.mock_release_json else fetch_json(API_URL))
        except urllib.error.HTTPError as error:
            if error.code == 404:
                print(json.dumps({"repository": REPO, "current": args.current,
                                  "update_available": False,
                                  "latest": None, "status": "no_stable_github_release"}, indent=2))
                return 3 if args.install else 0
            raise
        info = compare_release(release, args.current)
        print(json.dumps({key: value for key, value in info.items() if key != "asset_url"}, indent=2))
        if not args.install:
            return 0
        if not info["update_available"]:
            raise ValueError("Refusing no-op/downgrade: release is not newer than installed version")
        if args.mock_release_json:
            raise ValueError("Offline/mock-release installation is forbidden")
        if not args.device_url or not args.expect_firmware:
            raise ValueError("--install needs --device-url AND --expect-firmware")
        # Even with signature authentication on the gateway, limit to trusted
        # LAN and manual operator confirmation during the OTA-lab phase.
        import subprocess
        with tempfile.TemporaryDirectory(prefix="em-ha-fu-ota-") as directory:
            signed = Path(directory) / info["asset_name"]
            digest = download_signed_asset(info, signed)
            print("DOWNLOADED_SHA256", digest)
            uploader = Path(__file__).resolve().parents[1] / "firmware" / "tools" / "ota_upload.py"
            return subprocess.call([sys.executable, str(uploader),
                "--url", args.device_url, "--expect-version", args.expect_firmware, str(signed)])
    except (ValueError, OSError, urllib.error.URLError, json.JSONDecodeError) as exc:
        print("UPDATE_CHECK_FAILED", str(exc), file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
