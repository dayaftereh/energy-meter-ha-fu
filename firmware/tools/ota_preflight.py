#!/usr/bin/env python3
"""Read-only OTA readiness check for Energy Meter RP2040/W5500.

This tool never sends POST/PUT/PATCH/DELETE, never uploads firmware, and never
alters the gateway's persistent configuration. Use before G39 power-cut tests.
"""
from __future__ import annotations

import argparse
import json
import sys
import urllib.error
import urllib.parse
import urllib.request


class PreflightError(Exception):
    pass


def fetch_json(base: str, endpoint: str) -> dict:
    url = base.rstrip("/") + endpoint
    request = urllib.request.Request(url, method="GET", headers={"Accept": "application/json"})
    try:
        with urllib.request.urlopen(request, timeout=7) as response:
            if response.status != 200:
                raise PreflightError(f"{endpoint}: unexpected HTTP {response.status}")
            data = json.load(response)
    except (OSError, ValueError) as exc:
        raise PreflightError(f"{endpoint}: {exc}") from exc
    if not isinstance(data, dict) or (endpoint != "/api/v1/ota" and data.get("api_version") != 1):
        raise PreflightError(f"{endpoint}: invalid API JSON object")
    return data


def run(base: str) -> dict:
    uri = urllib.parse.urlsplit(base)
    if uri.scheme != "http" or not uri.hostname or uri.username or uri.password or uri.query or uri.fragment:
        raise PreflightError("Only a local HTTP gateway URL is supported")
    info = fetch_json(base, "/api/v1/info")
    ota = fetch_json(base, "/api/v1/ota")
    devices = fetch_json(base, "/api/v1/devices")
    readings = fetch_json(base, "/api/v1/measurements")

    firmware = info.get("firmware")
    if not isinstance(firmware, str) or not firmware.startswith("EM-HA-FU-"):
        raise PreflightError("Incompatible firmware identity")
    if ota.get("ota_supported") is not True:
        raise PreflightError("Signed OTA is not supported on target")
    if ota.get("mode") != "signed_rsa2048_pkcs1_sha256":
        raise PreflightError("OTA signature mode does not match expected safety policy")
    ds = devices.get("devices")
    if not isinstance(ds, list):
        raise PreflightError("Invalid device inventory")
    rs = readings.get("devices")
    if not isinstance(rs, list):
        raise PreflightError("Invalid measurement inventory")
    slots = {d.get("device_id") for d in ds if isinstance(d, dict) and d.get("enabled")}
    live = {d.get("device_id") for d in rs if isinstance(d, dict)}
    if not slots.issubset(live):
        raise PreflightError(f"Enabled devices missing in measurements: {sorted(slots - live)}")
    return {
        "result": "OTA_READ_ONLY_PREFLIGHT_PASS",
        "gateway": uri.hostname,
        "firmware": firmware,
        "device_count": len(ds),
        "enabled_devices": len(slots),
        "measurement_device_count": len(rs),
        "ota_mode": ota["mode"],
        "note": "No firmware was uploaded. Rollback and power-cut hardware gates remain pending.",
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--gateway", required=True, help="Local gateway base URL, e.g. http://192.168.1.50")
    args = parser.parse_args()
    try:
        print(json.dumps(run(args.gateway), ensure_ascii=False, indent=2))
    except PreflightError as exc:
        print(f"OTA_READ_ONLY_PREFLIGHT_FAIL: {exc}", file=sys.stderr)
        return 2
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
