"""Native Home Assistant custom integration for Energy Meter HA-FU.

Task 4: shared REST coordinator and sensor platform; real Home Assistant
deployment is reserved for task 9.
"""

from __future__ import annotations

from homeassistant.config_entries import ConfigEntry
from homeassistant.core import HomeAssistant
from homeassistant.exceptions import ConfigEntryNotReady
from homeassistant.helpers.aiohttp_client import async_get_clientsession

from .client import EnergyMeterClient
from .const import CONF_HOST, CONF_MAC, DOMAIN
from .coordinator import EnergyMeterCoordinator


async def async_setup(hass: HomeAssistant, config: dict) -> bool:
    """Initialize integration storage."""
    hass.data.setdefault(DOMAIN, {})
    return True


async def async_setup_entry(hass: HomeAssistant, entry: ConfigEntry) -> bool:
    """Create the shared gateway poller and read an initial valid snapshot."""
    client = EnergyMeterClient(async_get_clientsession(hass), entry.data[CONF_HOST])
    coordinator = EnergyMeterCoordinator(hass, client, entry_id=entry.entry_id)
    try:
        await coordinator.async_config_entry_first_refresh()
    except Exception as exc:
        # Keep setup retryable when the gateway is temporarily offline. The
        # unhandled exception is mapped by HA core as a retryable setup error.
        raise ConfigEntryNotReady(f"Energy Meter gateway unavailable: {exc}") from exc
    hass.data.setdefault(DOMAIN, {})[entry.entry_id] = coordinator
    await hass.config_entries.async_forward_entry_setups(entry, ["sensor", "binary_sensor", "update"])
    return True


async def async_unload_entry(hass: HomeAssistant, entry: ConfigEntry) -> bool:
    """Drop coordinator reference; HA disposes its refresh timer on removal."""
    if not await hass.config_entries.async_unload_platforms(entry, ["sensor", "binary_sensor", "update"]):
        return False
    entries = hass.data.get(DOMAIN)
    if entries is not None:
        entries.pop(entry.entry_id, None)
        if not entries:
            hass.data.pop(DOMAIN, None)
    return True
