"""Safe, host-side GitHub Release selection and signed OTA transfer helpers.

No firmware signing keys and no automatic OTA. Install remains disabled until
a future controlled hardware recovery/power-cut acceptance has passed.
"""

from __future__ import annotations

import asyncio
import hashlib
import re
from typing import Any
from urllib.parse import urlsplit

import aiohttp

REPO = "dayaftereh/energy-meter-ha-fu"
API_RELEASE_URL = f"https://api.github.com/repos/{REPO}/releases/latest"
ASSET_RE = re.compile(r"^energy-meter-ha-fu-v(\d+\.\d+\.\d+)-ota\.ota$")
VERSION_RE = re.compile(r"^v?(\d+)\.(\d+)\.(\d+)$")
INSTALLED_RE = re.compile(r"^EM-HA-FU-(\d+\.\d+\.\d+)(?:-ota)?$")
MAX_OTA_BYTES = 1966080 + 256
MIN_OTA_BYTES = 16384 + 256
BOARD = "energy-meter-ha-fu/rp2040-w5500"
GITHUB_ASSET_HOSTS = frozenset({
    "github.com", "release-assets.githubusercontent.com",
    "objects.githubusercontent.com",
})


class FirmwareReleaseError(ValueError):
    """Missing, invalid or unsafe release payload."""


def parse_version(text: str) -> tuple[int, int, int]:
    """Strict stable semantic version, without prerelease/build tags."""
    match = VERSION_RE.fullmatch(text)
    if not match:
        raise FirmwareReleaseError(f"Invalid stable firmware version: {text!r}")
    return tuple(int(part) for part in match.groups())


def installed_version(firmware: str) -> str:
    """Extract vMAJOR.MINOR.PATCH from the actual gateway firmware string."""
    match = INSTALLED_RE.fullmatch(firmware)
    if not match:
        raise FirmwareReleaseError("Unsupported installed firmware version")
    return "v" + match.group(1)


def resolve_release(data: dict[str, Any]) -> dict[str, Any]:
    """Validate official stable release metadata and matching signed OTA asset."""
    if not isinstance(data, dict) or data.get("draft") or data.get("prerelease"):
        raise FirmwareReleaseError("Not a stable GitHub Release")
    version = data.get("tag_name", "")
    target = parse_version(version)
    matches = []
    for asset in data.get("assets", []):
        name = asset.get("name", "")
        match = ASSET_RE.fullmatch(name)
        if not match:
            continue
        if parse_version(match.group(1)) != target:
            raise FirmwareReleaseError("Asset version differs from release tag")
        link = asset.get("browser_download_url", "")
        if not link.startswith(
            f"https://github.com/{REPO}/releases/download/{version}/"
        ):
            raise FirmwareReleaseError("Untrusted OTA asset URL")
        if not isinstance(asset.get("size"), int) or not (
            MIN_OTA_BYTES <= asset["size"] <= MAX_OTA_BYTES
        ):
            raise FirmwareReleaseError("OTA asset size outside signed firmware limits")
        matches.append(asset)
    if len(matches) != 1:
        raise FirmwareReleaseError("Exactly one signed OTA asset required")
    asset = matches[0]
    return {
        "version": "v" + ".".join(map(str, target)),
        "download_url": asset["browser_download_url"],
        "asset_size": asset["size"],
        "sha256": asset.get("digest"),
        "release_url": data.get("html_url", ""),
        "notes": str(data.get("body") or "")[:255],
    }


def is_upgrade(release: dict[str, Any], current: str) -> bool:
    return parse_version(release["version"]) > parse_version(current)


class ReleaseClient:
    """Fetch GitHub metadata without the RP2040 having to support HTTPS."""

    def __init__(self, session: aiohttp.ClientSession) -> None:
        self._session = session

    async def latest(self) -> dict[str, Any] | None:
        try:
            async with asyncio.timeout(12):
                async with self._session.get(
                    API_RELEASE_URL,
                    headers={
                        "Accept": "application/vnd.github+json",
                        "User-Agent": "energy-meter-ha-fu-ha-integration",
                    },
                    allow_redirects=False,
                ) as response:
                    if response.status == 404:
                        return None
                    if response.status != 200:
                        raise FirmwareReleaseError(
                            f"GitHub Release lookup HTTP {response.status}"
                        )
                    payload = await response.json(content_type="application/json")
        except (aiohttp.ClientError, OSError, asyncio.TimeoutError) as exc:
            raise FirmwareReleaseError("GitHub Release lookup unavailable") from exc
        return resolve_release(payload)

    async def download(self, release: dict[str, Any]) -> bytes:
        """Bounded download, asset-integrity validation; gateway verifies RSA."""
        url = release["download_url"]
        if not url.startswith(
            f"https://github.com/{REPO}/releases/download/"
        ):
            raise FirmwareReleaseError("Unexpected OTA source")
        try:
            async with asyncio.timeout(35):
                async with self._session.get(url, allow_redirects=True) as response:
                    final = urlsplit(str(response.url))
                    if final.scheme != "https" or final.hostname not in GITHUB_ASSET_HOSTS:
                        raise FirmwareReleaseError("Unexpected GitHub redirect host")
                    if response.status != 200:
                        raise FirmwareReleaseError(f"Release download HTTP {response.status}")
                    length = response.content_length
                    if length is not None and length > MAX_OTA_BYTES:
                        raise FirmwareReleaseError("Firmware exceeds maximum OTA size")
                    chunks: list[bytes] = []
                    size = 0
                    async for chunk in response.content.iter_chunked(65536):
                        size += len(chunk)
                        if size > MAX_OTA_BYTES:
                            raise FirmwareReleaseError("Firmware exceeds maximum OTA size")
                        chunks.append(chunk)
        except (aiohttp.ClientError, OSError, asyncio.TimeoutError) as exc:
            raise FirmwareReleaseError("Firmware download failed") from exc
        content = b"".join(chunks)
        if not MIN_OTA_BYTES <= len(content) <= MAX_OTA_BYTES:
            raise FirmwareReleaseError("Firmware image has invalid length")
        if len(content) != release["asset_size"]:
            raise FirmwareReleaseError("GitHub Release asset size mismatch")
        expected = release.get("sha256")
        if expected and expected.startswith("sha256:"):
            if hashlib.sha256(content).hexdigest() != expected[7:].lower():
                raise FirmwareReleaseError("GitHub Release SHA256 checksum mismatch")
        return content

    async def upload(self, device_url: str, package: bytes, version: str) -> None:
        """Stage signed OTA at trusted device and prove its version post-reboot.

        The upload NEVER bypasses the RP2040's baked-in RSA signature check.
        Do not expose this routine through an HA install button until hardware
        recovery and power-cut behavior have been accepted.
        """
        base = device_url.rstrip("/")
        try:
            async with asyncio.timeout(12):
                async with self._session.get(
                    base + "/api/v1/ota", allow_redirects=False
                ) as response:
                    if response.status != 200:
                        raise FirmwareReleaseError("Device OTA endpoint unavailable")
                    meta = await response.json(content_type="application/json")
            if (
                not meta.get("ota_supported")
                or meta.get("mode") != "signed_rsa2048_pkcs1_sha256"
            ):
                raise FirmwareReleaseError("Signed OTA support not advertised")
            async with asyncio.timeout(105):
                async with self._session.post(
                    base + "/api/v1/ota", data=package,
                    headers={
                        "Content-Type": "application/octet-stream",
                        "X-OTA-Board": BOARD,
                    },
                    allow_redirects=False,
                ) as response:
                    if response.status != 200:
                        raise FirmwareReleaseError(
                            f"Device rejected signed OTA: HTTP {response.status}"
                        )
                    result = await response.json(content_type="application/json")
            if result.get("ok") is not True:
                raise FirmwareReleaseError("Device did not accept signed firmware")
            expected = f"EM-HA-FU-{version.removeprefix('v')}-ota"
            for _ in range(24):
                await asyncio.sleep(2)
                try:
                    async with asyncio.timeout(4):
                        async with self._session.get(
                            base + "/api/v1/info", allow_redirects=False
                        ) as response:
                            if response.status != 200:
                                continue
                            data = await response.json(content_type="application/json")
                    if data.get("firmware") == expected:
                        return
                except (aiohttp.ClientError, OSError, asyncio.TimeoutError):
                    continue
            raise FirmwareReleaseError(
                f"OTA reboot not verified as {expected}; USB recovery may be required"
            )
        except (aiohttp.ClientError, OSError, asyncio.TimeoutError) as exc:
            raise FirmwareReleaseError("Signed OTA connection failure") from exc
