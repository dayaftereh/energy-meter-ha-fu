"""Home Assistant sensor entities for validated RP2040 cached meter readings.

A coordinator owns all network I/O; entity getters only read memory.
The current platform creates entities at setup. Live addition/removal of slots
requires the registry reconciliation planned in roadmap task 5.
"""

from __future__ import annotations

import json
from pathlib import Path
from typing import Any

from homeassistant.components.sensor import (
    SensorDeviceClass,
    SensorEntity,
    SensorEntityDescription,
    SensorStateClass,
)
from homeassistant.core import HomeAssistant
from homeassistant.config_entries import ConfigEntry
from homeassistant.helpers.entity import DeviceInfo
from homeassistant.helpers.update_coordinator import CoordinatorEntity

from .const import CONF_MAC, DOMAIN
from .coordinator import EnergyMeterCoordinator


def _load_schema() -> dict[str, dict[str, Any]]:
    """Read the packaged, versioned schema. No network I/O."""
    with (Path(__file__).parent / "measurement_schema.json").open(
        encoding="utf-8"
    ) as handle:
        return json.load(handle)["fields"]


SENSOR_FIELDS = _load_schema()

LABELS = {
    "voltage_v": "Voltage",
    "current_a": "Current",
    "active_power_w": "Active power",
    "apparent_power_va": "Apparent power",
    "reactive_power_var": "Reactive power",
    "frequency_hz": "Frequency",
    "power_factor": "Power factor",
    "energy_import_kwh": "Energy import",
    "energy_export_kwh": "Energy export",
}


def _base_field_key(key: str) -> str:
    """Map DAC candidate keys to readable labels without altering identity."""
    return key.replace("_candidate_", "_").replace("_candidate", "")


def _description(field: str) -> SensorEntityDescription:
    meta = SENSOR_FIELDS[field]
    return SensorEntityDescription(
        key=field,
        name=LABELS.get(_base_field_key(field), field.replace("_", " ").capitalize()),
        native_unit_of_measurement=meta["unit"],
        device_class=SensorDeviceClass(meta["device_class"]),
        # Candidates may carry nonvalidated energy values. They are never
        # exposed as total_increasing energy statistics until verified.
        state_class=(
            SensorStateClass(meta["state_class"])
            if meta["verification"] != "provisional"
            or meta["device_class"] != "energy"
            else None
        ),
        suggested_display_precision=meta["suggested_precision"],
        entity_registry_enabled_default=meta["verification"] != "provisional",
    )


class EnergyMeterSensor(CoordinatorEntity[EnergyMeterCoordinator], SensorEntity):
    """One cached numeric field for one stable slave slot."""

    _attr_has_entity_name = True
    _attr_should_poll = False

    def __init__(
        self,
        coordinator: EnergyMeterCoordinator,
        gateway_mac: str,
        device: dict[str, Any],
        field: str,
    ) -> None:
        super().__init__(coordinator)
        slot = device["slot"]
        self._device_id = device["device_id"]
        self._field_name = field
        self.entity_description = _description(field)
        self._attr_unique_id = f"{DOMAIN}_{gateway_mac.replace(':', '')}_m{slot}_{field}"
        self._attr_device_info = DeviceInfo(
            identifiers={(DOMAIN, f"{gateway_mac.lower()}_m{slot}")},
            name=device["name"],
            manufacturer="Energy Meter HA-FU",
            model=device["driver_type"],
            via_device=(DOMAIN, gateway_mac.lower()),
        )

    @property
    def native_value(self) -> float | None:
        """A missing/stale value is unavailable, not zero."""
        value = self.coordinator.reading(self._device_id, self._field_name)
        # A cumulative energy counter cannot be negative. An invalid signed
        # register/overflow is unavailable, not a negative HA energy total.
        if (
            value is not None
            and self.entity_description.state_class == SensorStateClass.TOTAL_INCREASING
            and value < 0
        ):
            return None
        return value

    @property
    def available(self) -> bool:
        """Offline coordinator or invalid cached field implies unavailable."""
        return super().available and self.native_value is not None


async def async_setup_entry(
    hass: HomeAssistant,
    entry: ConfigEntry,
    async_add_entities,
) -> None:
    """Register initial sensors after the coordinator first refresh.

    Dynamic adding/removing meter slots is implemented in roadmap task 5.
    """
    coordinator: EnergyMeterCoordinator = hass.data[DOMAIN][entry.entry_id]
    gateway_mac = entry.data[CONF_MAC].lower()
    entities: list[EnergyMeterSensor] = []
    for device_id, device in coordinator.devices.items():
        if not device["enabled"]:
            continue
        fields = (
            next(
                (
                    item["fields"]
                    for item in coordinator.data.get("devices", [])
                    if item["device_id"] == device_id
                ),
                {},
            )
            if coordinator.data else {}
        )
        for field in fields:
            if field not in SENSOR_FIELDS:
                continue
            entities.append(EnergyMeterSensor(coordinator, gateway_mac, device, field))
    async_add_entities(entities)
