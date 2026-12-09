"""Home Assistant sensor entities for validated RP2040 cached meter readings.

A coordinator owns all network I/O; entity getters only read memory.
Inventory additions and removals are reconciled on coordinator updates.
"""

from __future__ import annotations

import asyncio
import json
from pathlib import Path
from typing import Any

from homeassistant.helpers.entity import EntityCategory
from homeassistant.components.sensor import (
    SensorDeviceClass,
    SensorEntity,
    SensorEntityDescription,
    SensorStateClass,
)
from homeassistant.core import HomeAssistant
from homeassistant.config_entries import ConfigEntry
from homeassistant.helpers.entity import DeviceInfo
from homeassistant.helpers import device_registry as dr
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
        name=None,
        translation_key=_base_field_key(field),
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


def _meter_info(mac, device, gateway_device_id=None):
    """Readable hardware model and collision-resistant device namespace."""
    slot = device["slot"]
    model = {"dac1100_v2_candidate": "DAC1100 V2", "ws100_1943": "WS100"}.get(
        device["driver_type"], device["driver_type"]
    )
    link = {"via_device_id": gateway_device_id} if gateway_device_id else {}
    return DeviceInfo(
        identifiers={(DOMAIN, f"{mac.lower()}_m{slot}")},
        name=f"Energy Meter {mac.replace(':', '').lower()} M{slot:02d} {device['name']}",
        manufacturer="Energy Meter HA-FU",
        model=model,
        **link,
    )


class GatewayDiagnosticSensor(CoordinatorEntity[EnergyMeterCoordinator], SensorEntity):
    """Diagnostic attributes are read from the gateway's cached info/network."""

    _attr_has_entity_name = True
    _attr_should_poll = False
    _attr_entity_category = EntityCategory.DIAGNOSTIC

    def __init__(self, coordinator, mac: str, gateway_id: str, key: str) -> None:
        super().__init__(coordinator)
        self._key = key
        self._mac = mac
        self._attr_unique_id = f"{DOMAIN}_{mac.replace(':', '')}_gateway_{key}"
        self._attr_translation_key = f"gateway_{key}"
        self._attr_device_info = DeviceInfo(identifiers={(DOMAIN, mac)})
        self._attr_icon = "mdi:ip-network" if key == "ip" else "mdi:network"

    @property
    def native_value(self) -> str | None:
        if self._key == "mac":
            return self._mac
        value = self.coordinator.info.get("ip")
        return value if isinstance(value, str) and value else None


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
        gateway_device_id: str | None = None,
    ) -> None:
        super().__init__(coordinator)
        slot = device["slot"]
        self._device_id = device["device_id"]
        self._slave_id = device["slave_id"]
        self._driver_type = device["driver_type"]
        self._field_name = field
        self.entity_description = _description(field)
        self._attr_unique_id = f"{DOMAIN}_{gateway_mac.replace(':', '')}_m{slot}_{field}"
        self._attr_device_info = _meter_info(gateway_mac, device, gateway_device_id)
        self._attr_suggested_object_id = (
            f"energy_meter_{gateway_mac.replace(':', '').lower()}_m{slot:02d}_{_base_field_key(field)}"
        )

    @property
    def native_value(self) -> float | None:
        """A missing/stale value is unavailable, not zero."""
        current = self.coordinator.devices.get(self._device_id)
        if current is None or not current.get("enabled", False):
            return None
        # Slot reconfiguration can replace a different slave/driver. A stale
        # measurement from the previous identity must not be used as new data.
        if current.get("slave_id") != self._slave_id or current.get("driver_type") != self._driver_type:
            return None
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


class MeterSensorRegistry:
    """Reconcile active sensor entities against the inventory and snapshot.

    Preserve entity-registry IDs and user customizations on removal. Removing
    a transient entity object (async_remove) is NOT destructive registry deletion.
    """

    def __init__(
        self,
        coordinator: EnergyMeterCoordinator,
        gateway_mac: str,
        async_add_entities,
        gateway_device_id: str | None = None,
    ) -> None:
        self.coordinator = coordinator
        self.gateway_mac = gateway_mac
        self.gateway_device_id = gateway_device_id
        self._async_add_entities = async_add_entities
        self._active: dict[str, EnergyMeterSensor] = {}
        self._lock = asyncio.Lock()

    @staticmethod
    def _identity(device: dict[str, Any], field: str) -> str:
        # Keep the registry stable across configuration/label changes.
        return f"{device['device_id']}_{field}"

    def _desired(self) -> dict[str, tuple[dict[str, Any], str]]:
        wanted: dict[str, tuple[dict[str, Any], str]] = {}
        snapshot = {
            item["device_id"]: item
            for item in (self.coordinator.data or {}).get("devices", [])
        }
        for device_id, device in self.coordinator.devices.items():
            if not device.get("enabled", False):
                continue
            sample = snapshot.get(device_id, {})
            # Never mislabel readings buffered for another Modbus slave.
            if sample.get("slave_id") != device["slave_id"]:
                continue
            provisional = device["driver_type"] == "dac1100_v2_candidate"
            for field in sample.get("fields", {}):
                if (
                    field in SENSOR_FIELDS
                    and (SENSOR_FIELDS[field]["verification"] == "provisional")
                    == provisional
                ):
                    wanted[self._identity(device, field)] = (device, field)
        return wanted

    async def async_reconcile(self) -> None:
        """Add/remove entities without restarting HA or touching config entries."""
        if not self.coordinator.last_update_success:
            return
        async with self._lock:
            wanted = self._desired()
            removed = sorted(set(self._active) - set(wanted))
            for key in removed:
                entity = self._active.pop(key)
                if getattr(entity, "hass", None) is not None:
                    await entity.async_remove()
            new_entities: list[EnergyMeterSensor] = []
            for key, (device, field) in wanted.items():
                current = self._active.get(key)
                if current is not None:
                    # Slot identity may be reconfigured; update metadata
                    # without emitting a duplicate entity with the same ID.
                    current._slave_id = device["slave_id"]
                    current._driver_type = device["driver_type"]
                    current._attr_device_info = _meter_info(
                        self.gateway_mac, device, self.gateway_device_id
                    )
                    continue
                new = EnergyMeterSensor(self.coordinator, self.gateway_mac, device, field, self.gateway_device_id)
                self._active[key] = new
                new_entities.append(new)
            if new_entities:
                self._async_add_entities(new_entities)


async def async_setup_entry(
    hass: HomeAssistant,
    entry: ConfigEntry,
    async_add_entities,
) -> None:
    """Register gateway and reconcile up to 32 slaves on each refresh."""
    coordinator: EnergyMeterCoordinator = hass.data[DOMAIN][entry.entry_id]
    gateway_mac = entry.data[CONF_MAC].lower()

    # Every child meter points at this explicit parent gateway device.
    registry = dr.async_get(hass)
    gateway = registry.async_get_or_create(
        config_entry_id=entry.entry_id,
        identifiers={(DOMAIN, gateway_mac)},
        manufacturer="Energy Meter HA-FU",
        model="RP2040 / W5500 Modbus RTU gateway",
        name=f"Energy Meter HA-FU {gateway_mac.replace(':', '')}",
        sw_version=coordinator.info.get("firmware"),
        connections={(dr.CONNECTION_NETWORK_MAC, gateway_mac)},
        configuration_url=entry.data["host"],
        serial_number=gateway_mac,
    )

    async_add_entities([
        GatewayDiagnosticSensor(coordinator, gateway_mac, gateway.id, "ip"),
        GatewayDiagnosticSensor(coordinator, gateway_mac, gateway.id, "mac"),
    ])

    manager = MeterSensorRegistry(coordinator, gateway_mac, async_add_entities, gateway.id)
    await manager.async_reconcile()

    # A coordinator listener runs on the HA event loop; do not spawn threads.
    # HA automatically cleans up the unsubscribe callback on entry unload.
    def on_update() -> None:
        hass.async_create_task(
            manager.async_reconcile(),
            f"{DOMAIN}_reconcile_{entry.entry_id}",
        )

    entry.async_on_unload(coordinator.async_add_listener(on_update))
