"""Gateway communication diagnostics for Home Assistant alerting.

The connectivity entity intentionally remains available when the gateway is
offline: the off state must be actionable rather than becoming unavailable.
"""

from __future__ import annotations

from homeassistant.components.binary_sensor import (
    BinarySensorDeviceClass,
    BinarySensorEntity,
)
from homeassistant.config_entries import ConfigEntry
from homeassistant.core import HomeAssistant
from homeassistant.helpers.entity import DeviceInfo, EntityCategory
from homeassistant.helpers.update_coordinator import CoordinatorEntity

from .const import CONF_MAC, DOMAIN
from .coordinator import EnergyMeterCoordinator


class EnergyMeterGatewayConnectivity(
    CoordinatorEntity[EnergyMeterCoordinator], BinarySensorEntity
):
    """Report the last shared gateway poll result without additional traffic."""

    _attr_has_entity_name = True
    _attr_should_poll = False
    _attr_device_class = BinarySensorDeviceClass.CONNECTIVITY
    _attr_entity_category = EntityCategory.DIAGNOSTIC
    _attr_translation_key = "gateway_connection"

    def __init__(self, coordinator: EnergyMeterCoordinator, mac: str) -> None:
        super().__init__(coordinator)
        normalized = mac.replace(":", "").lower()
        self._attr_unique_id = f"{DOMAIN}_{normalized}_gateway_connection"
        self._attr_device_info = DeviceInfo(
            identifiers={(DOMAIN, mac.lower())}
        )

    @property
    def available(self) -> bool:
        """Always report the last connection verdict, even during an outage."""
        return True

    @property
    def is_on(self) -> bool:
        """True means connected; False means communication unavailable."""
        return bool(self.coordinator.last_update_success)


async def async_setup_entry(
    hass: HomeAssistant, entry: ConfigEntry, async_add_entities
) -> None:
    """Attach one connectivity sensor to the existing gateway coordinator."""
    coordinator = hass.data[DOMAIN][entry.entry_id]
    async_add_entities([
        EnergyMeterGatewayConnectivity(coordinator, entry.data[CONF_MAC])
    ])
