"""Central Home Assistant DataUpdateCoordinator for a meter gateway.

All entities will share these cached snapshots. An HTTP measurement request
does not initiate a new RS485 transaction on the RP2040.
"""

from __future__ import annotations

from datetime import timedelta
from typing import Any

from homeassistant.helpers.update_coordinator import DataUpdateCoordinator, UpdateFailed

from .client import EnergyMeterApiError, EnergyMeterClient
from .const import DOMAIN

POLL_INTERVAL = timedelta(seconds=15)
DEVICE_REFRESH_CYCLES = 4
MAX_RETRY_SECONDS = 120


class EnergyMeterCoordinator(DataUpdateCoordinator[dict[str, Any]]):
    """Poll gateway cache and periodically reconcile configured slave slots."""

    def __init__(self, hass, client: EnergyMeterClient, *, entry_id: str) -> None:
        super().__init__(
            hass,
            logger=__import__("logging").getLogger(__name__),
            name=f"{DOMAIN}_{entry_id}",
            update_interval=POLL_INTERVAL,
        )
        self.client = client
        self.devices: dict[str, dict[str, Any]] = {}
        self.info: dict[str, Any] = {}
        self._poll_count = 0
        self._failures = 0

    async def _async_update_data(self) -> dict[str, Any]:
        """Get cached measurements; never synthesize zeroes for stale values."""
        try:
            # Refresh device inventory on first poll and then every 4 polls
            # to allow meter additions/deletions without restarting HA.
            refresh_devices = self._poll_count % DEVICE_REFRESH_CYCLES == 0
            if refresh_devices:
                devices_payload = await self.client.async_devices()
            else:
                devices_payload = None
            if self._poll_count == 0:
                info = await self.client.async_info()
            else:
                info = None
            readings = await self.client.async_measurements()
        except EnergyMeterApiError as exc:
            # Exponential scheduled retry: 15s, 30s, 60s, 120s max.
            # HA's coordinator handles scheduling, not our own background tasks.
            self._failures += 1
            self.update_interval = timedelta(
                seconds=min(15 * (2 ** min(self._failures - 1, 3)), MAX_RETRY_SECONDS)
            )
            # HA marks the coordinator unavailable on failure; do not zero-fill.
            raise UpdateFailed(str(exc)) from exc

        self._failures = 0
        self.update_interval = POLL_INTERVAL
        if devices_payload is not None:
            self.devices = {
                device["device_id"]: device
                for device in devices_payload["devices"]
            }
        if info is not None:
            self.info = info
        self._poll_count += 1
        return readings

    def reading(self, device_id: str, field_name: str) -> float | None:
        """Return a fresh value, or None for unknown/stale/unavailable data."""
        if not self.last_update_success or not self.data:
            return None
        for item in self.data.get("devices", []):
            if item.get("device_id") != device_id:
                continue
            field = item.get("fields", {}).get(field_name)
            if not isinstance(field, dict) or field.get("status") != "ok":
                return None
            value = field.get("value")
            return float(value) if type(value) in (int, float) else None
        return None
