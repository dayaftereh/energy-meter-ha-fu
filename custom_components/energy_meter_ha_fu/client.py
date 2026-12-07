"""Async read-only REST API client for Energy Meter HA-FU.

Only GET endpoints are used. Measurement GETs read the gateway's RAM cache;
the client never triggers extra Modbus RTU reads or writes configuration.
"""

from __future__ import annotations

import asyncio
import math
from collections.abc import Mapping
from typing import Any

import aiohttp


class EnergyMeterApiError(Exception):
    """The gateway rejected a request or returned an invalid response."""


class EnergyMeterConnectionError(EnergyMeterApiError):
    """The gateway cannot be reached in the allotted time."""


class EnergyMeterClient:
    """Small async HTTP adapter; session is owned by Home Assistant."""

    def __init__(
        self, session: aiohttp.ClientSession, base_url: str, *, timeout: float = 7.0
    ) -> None:
        self._session = session
        self._base_url = base_url.rstrip("/")
        self._timeout = timeout

    async def _get_json(self, path: str) -> dict[str, Any]:
        try:
            async with asyncio.timeout(self._timeout):
                async with self._session.get(
                    self._base_url + path, allow_redirects=False
                ) as response:
                    if response.status != 200:
                        raise EnergyMeterApiError(
                            f"GET {path} returned HTTP {response.status}"
                        )
                    payload = await response.json(content_type="application/json")
        except (aiohttp.ClientError, OSError, asyncio.TimeoutError) as exc:
            raise EnergyMeterConnectionError(f"GET {path}: {exc}") from exc
        except (ValueError, TypeError) as exc:
            raise EnergyMeterApiError(f"GET {path}: invalid JSON") from exc
        if not isinstance(payload, dict):
            raise EnergyMeterApiError(f"GET {path}: expected JSON object")
        return payload

    @staticmethod
    def _api_v1(data: Mapping[str, Any], path: str) -> None:
        if data.get("api_version") != 1 or type(data.get("api_version")) is not int:
            raise EnergyMeterApiError(f"{path}: unsupported API version")

    async def async_info(self) -> dict[str, Any]:
        payload = await self._get_json("/api/v1/info")
        self._api_v1(payload, "/api/v1/info")
        if not isinstance(payload.get("firmware"), str) or not payload["firmware"].startswith("EM-HA-FU-"):
            raise EnergyMeterApiError("Not an Energy Meter gateway")
        return payload

    async def async_devices(self) -> dict[str, Any]:
        payload = await self._get_json("/api/v1/devices")
        self._api_v1(payload, "/api/v1/devices")
        devices = payload.get("devices")
        if not isinstance(devices, list) or len(devices) > 32:
            raise EnergyMeterApiError("Invalid devices list")
        seen_slots: set[int] = set()
        for device in devices:
            if not isinstance(device, dict):
                raise EnergyMeterApiError("Invalid device entry")
            slot, slave = device.get("slot"), device.get("slave_id")
            if (
                type(slot) is not int or not 1 <= slot <= 32
                or type(slave) is not int or not 1 <= slave <= 247
                or device.get("device_id") != f"m{slot}"
                or device.get("driver_type") not in ("ws100_1943", "dac1100_v2_candidate")
                or type(device.get("enabled")) is not bool
                or slot in seen_slots
            ):
                raise EnergyMeterApiError("Invalid or duplicate device/slot")
            seen_slots.add(slot)
        return payload

    async def async_measurements(self) -> dict[str, Any]:
        payload = await self._get_json("/api/v1/measurements")
        self._api_v1(payload, "/api/v1/measurements")
        if not isinstance(payload.get("polling"), bool):
            raise EnergyMeterApiError("Invalid polling state")
        devices = payload.get("devices")
        if not isinstance(devices, list) or len(devices) > 32:
            raise EnergyMeterApiError("Invalid measurement device list")
        ids: set[str] = set()
        for device in devices:
            if (
                not isinstance(device, dict)
                or not isinstance(device.get("device_id"), str)
                or not isinstance(device.get("fields"), dict)
                or device["device_id"] in ids
            ):
                raise EnergyMeterApiError("Invalid measurement device")
            ids.add(device["device_id"])
            for name, field in device["fields"].items():
                if (
                    not isinstance(name, str) or not isinstance(field, dict)
                    or field.get("status") not in ("ok", "stale", "unknown")
                ):
                    raise EnergyMeterApiError("Invalid measurement field")
                value = field.get("value")
                if field["status"] == "ok" and (
                    type(value) not in (int, float) or not math.isfinite(value)
                ):
                    raise EnergyMeterApiError("An OK field must contain a finite numeric value")
        return payload
