"""Native Home Assistant custom integration for Energy Meter HA-FU.

Roadmap task 2: setup/unload lifecycle only. REST coordinator, sensor platform,
Zeroconf service advertisement and OTA entity belong to later tasks.
"""

from __future__ import annotations

from homeassistant.config_entries import ConfigEntry
from homeassistant.core import HomeAssistant

from .const import DOMAIN


async def async_setup(hass: HomeAssistant, config: dict) -> bool:
    """Initialize integration domain without touching other installations."""
    hass.data.setdefault(DOMAIN, {})
    return True


async def async_setup_entry(hass: HomeAssistant, entry: ConfigEntry) -> bool:
    """Stage an entry. Sensor forwarding is enabled in a later milestone."""
    hass.data.setdefault(DOMAIN, {})[entry.entry_id] = {
        "host": entry.data["host"],
        "mac": entry.data["mac"],
    }
    return True


async def async_unload_entry(hass: HomeAssistant, entry: ConfigEntry) -> bool:
    """Release cached entry data, with no background tasks to leak."""
    entries = hass.data.get(DOMAIN)
    if entries is not None:
        entries.pop(entry.entry_id, None)
        if not entries:
            hass.data.pop(DOMAIN, None)
    return True
