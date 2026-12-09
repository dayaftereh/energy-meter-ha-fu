"""Explicitly user-initiated signed firmware OTA updates via Home Assistant.

No automatic firmware installation. Update button delegates to the RP2040's
embedded RSA-2048/SHA256 signature check; USB recovery can still be necessary
if a valid signed image fails to boot.
"""

from __future__ import annotations

from datetime import timedelta

from homeassistant.components.update import UpdateDeviceClass, UpdateEntity, UpdateEntityFeature
from homeassistant.core import HomeAssistant
from homeassistant.config_entries import ConfigEntry
from homeassistant.exceptions import HomeAssistantError
from homeassistant.helpers.aiohttp_client import async_get_clientsession
from homeassistant.helpers.entity import DeviceInfo

from .const import CONF_MAC, DOMAIN
from .release import (
    FirmwareReleaseError,
    ReleaseClient,
    installed_version,
    is_upgrade,
    parse_version,
)

SCAN_INTERVAL = timedelta(hours=6)
ALLOW_FIRMWARE_INSTALL = True  # Explicit G41 operator approval: manual install ONLY.


class EnergyMeterFirmwareUpdate(UpdateEntity):
    """Offer stable signed firmware on explicit user click only."""

    _attr_has_entity_name = True
    _attr_name = "Firmware"
    _attr_device_class = UpdateDeviceClass.FIRMWARE
    _attr_should_poll = True
    _attr_supported_features = UpdateEntityFeature.INSTALL  # User manually invokes update.install.

    def __init__(self, entry: ConfigEntry, coordinator, session) -> None:
        self.coordinator = coordinator
        self.client = ReleaseClient(session)
        self._entry = entry
        mac = entry.data[CONF_MAC].lower()
        self._attr_unique_id = f"{DOMAIN}_{mac.replace(':', '')}_firmware"
        self._attr_device_info = DeviceInfo(identifiers={(DOMAIN, mac)})
        self._attr_title = "Energy Meter HA-FU"
        self._attr_installed_version = installed_version(
            coordinator.info["firmware"]
        )
        self._attr_latest_version = self._attr_installed_version
        self._release = None

    def version_is_newer(self, latest_version: str, installed_version: str) -> bool:
        """Explicit numeric semver prevents lexicographic 1.10 vs 1.9 errors."""
        return parse_version(latest_version) > parse_version(installed_version)

    async def async_update(self) -> None:
        """Refresh firmware and release metadata on HA's update scan interval."""
        self._attr_installed_version = installed_version(
            self.coordinator.info["firmware"]
        )
        try:
            release = await self.client.latest()
        except FirmwareReleaseError as exc:
            # Do not advertise a new firmware if GitHub is inaccessible.
            self._release = None
            self._attr_latest_version = self._attr_installed_version
            self._attr_release_url = None
            self._attr_release_summary = None
            raise HomeAssistantError(str(exc)) from exc

        self._release = release
        self._attr_latest_version = (
            release["version"]
            if release and is_upgrade(release, self._attr_installed_version)
            else self._attr_installed_version
        )
        self._attr_release_url = release["release_url"] if release else None
        self._attr_release_summary = release["notes"] if release else None

    async def async_install(
        self, version: str | None, backup: bool, **kwargs
    ) -> None:
        """Apply a verified signed release only after a manual HA install request."""
        if not ALLOW_FIRMWARE_INSTALL:
            raise HomeAssistantError(
                "Signed OTA installation is disabled pending RP2040 rollback/"
                "power-cut hardware acceptance"
            )
        if backup:
            raise HomeAssistantError(
                "Home Assistant cannot back up RP2040 firmware configuration"
            )
        release = self._release
        if not release or not is_upgrade(release, self._attr_installed_version):
            raise HomeAssistantError("No newer signed OTA release available")
        if version is not None and parse_version(version) != parse_version(
            release["version"]
        ):
            raise HomeAssistantError("Requested version differs from offered release")
        package = await self.client.download(release)
        await self.client.upload(
            self._entry.data["host"], package, release["version"]
        )


async def async_setup_entry(
    hass: HomeAssistant, entry: ConfigEntry, async_add_entities
) -> None:
    """Register one firmware-update notification per gateway."""
    coordinator = hass.data[DOMAIN][entry.entry_id]
    update = EnergyMeterFirmwareUpdate(
        entry, coordinator, async_get_clientsession(hass)
    )
    async_add_entities([update], update_before_add=True)
