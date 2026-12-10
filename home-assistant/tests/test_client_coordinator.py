"""Offline test doubles for task 3: async REST client, HA coordinator and retry.

No network, no HA installation, and no new Modbus RTU reads.
"""
import asyncio
import importlib
import json
from pathlib import Path
import sys
import types
import unittest
from unittest.mock import patch

ROOT=Path(__file__).resolve().parents[2]
FIX=ROOT/"home-assistant"/"tests"/"fixtures"
sys.path.insert(0,str(ROOT))

def fixture(name):
    return json.loads((FIX/(name+".json")).read_text("utf-8"))

class FakeResponse:
    def __init__(self, value=None, *, status=200, delay=0, exc=None):
        self.value=value
        self.status=status
        self.delay=delay
        self.exc=exc
    async def __aenter__(self):
        if self.delay:await asyncio.sleep(self.delay)
        if self.exc:raise self.exc
        return self
    async def __aexit__(self, *args):return False
    async def json(self, **kwargs):return self.value

class FakeSession:
    def __init__(self, responses):
        self.responses=responses
        self.paths=[]
    def get(self, url, **kwargs):
        self.paths.append(url)
        assert kwargs["allow_redirects"] is False
        path=url.split("/api/v1/")[-1]
        response=self.responses.get(path)
        if isinstance(response,list):
            response=response.pop(0)
        if response is None:raise OSError("no route")
        if isinstance(response, BaseException):raise response
        if isinstance(response,FakeResponse):return response
        return FakeResponse(response)

def stubs():
    ha=types.ModuleType("homeassistant")
    config_entries=types.ModuleType("homeassistant.config_entries")
    config_entries.ConfigEntry=object
    core=types.ModuleType("homeassistant.core")
    core.HomeAssistant=object
    exceptions=types.ModuleType("homeassistant.exceptions")
    exceptions.ConfigEntryNotReady=type("ConfigEntryNotReady",(Exception,),{})
    exceptions.HomeAssistantError=type("HomeAssistantError",(Exception,),{})
    helpers=types.ModuleType("homeassistant.helpers")
    aiohttp_client=types.ModuleType("homeassistant.helpers.aiohttp_client")
    aiohttp_client.async_get_clientsession=lambda _:FakeSession({})
    updates=types.ModuleType("homeassistant.helpers.update_coordinator")
    class UpdateFailed(Exception):pass
    class DataUpdateCoordinator:
        def __class_getitem__(cls, anything):return cls
        def __init__(self, hass, **kwargs):
            self.hass=hass
            self.update_interval=kwargs["update_interval"]
            self.last_update_success=False
            self.data=None
        async def async_refresh(self):
            try:
                self.data=await self._async_update_data()
                self.last_update_success=True
                for callback in list(getattr(self,"listeners",[])):callback()
            except UpdateFailed:
                self.last_update_success=False
                raise
        async def async_config_entry_first_refresh(self):
            await self.async_refresh()
        def async_add_listener(self, callback):
            if not hasattr(self,"listeners"):self.listeners=[]
            self.listeners.append(callback)
            def remove():
                if callback in self.listeners:self.listeners.remove(callback)
            return remove
    updates.UpdateFailed=UpdateFailed
    updates.DataUpdateCoordinator=DataUpdateCoordinator
    aiohttp=types.ModuleType("aiohttp")
    aiohttp.ClientSession=object
    aiohttp.ClientError=type("ClientError",(Exception,),{})
    ha.config_entries=config_entries
    sensor_mod=types.ModuleType("homeassistant.components.sensor")
    class SensorDeviceClass(str):
        pass
    class SensorStateClass(str):
        MEASUREMENT="measurement"
        TOTAL_INCREASING="total_increasing"
        TOTAL="total"
    class SensorEntityDescription:
        def __init__(self,**kwargs):
            self.__dict__.update(kwargs)
    class SensorEntity:
        pass
    sensor_mod.SensorDeviceClass=SensorDeviceClass
    sensor_mod.SensorStateClass=SensorStateClass
    sensor_mod.SensorEntityDescription=SensorEntityDescription
    sensor_mod.SensorEntity=SensorEntity
    binary_mod=types.ModuleType("homeassistant.components.binary_sensor")
    binary_mod.BinarySensorDeviceClass=types.SimpleNamespace(CONNECTIVITY="connectivity")
    binary_mod.BinarySensorEntity=type("BinarySensorEntity",(),{})

    update_mod=types.ModuleType("homeassistant.components.update")
    update_mod.UpdateDeviceClass=types.SimpleNamespace(FIRMWARE="firmware")
    from enum import IntFlag
    class UpdateEntityFeature(IntFlag):
        INSTALL=1
    update_mod.UpdateEntityFeature=UpdateEntityFeature
    update_mod.UpdateEntity=type("UpdateEntity",(),{})
    components_mod=types.ModuleType("homeassistant.components")
    entity_mod=types.ModuleType("homeassistant.helpers.entity")
    entity_mod.DeviceInfo=lambda **kwargs:kwargs
    entity_mod.EntityCategory=type("EntityCategory",(),{"DIAGNOSTIC":"diagnostic"})
    device_registry=types.ModuleType("homeassistant.helpers.device_registry")
    class Registry:
        def __init__(self):self.created=[]
        def async_get_or_create(self,**kwargs):
            self.created.append(kwargs)
            return types.SimpleNamespace(id="gateway-registry-id", **kwargs)
    shared_registry=Registry()
    device_registry.async_get=lambda hass:shared_registry
    device_registry.CONNECTION_NETWORK_MAC="mac"
    class CoordinatorEntity:
        def __class_getitem__(cls,value):return cls
        def __init__(self,coordinator):self.coordinator=coordinator
        @property
        def available(self):return self.coordinator.last_update_success
    updates.CoordinatorEntity=CoordinatorEntity
    return {
        "homeassistant.components":components_mod,
        "homeassistant.components.sensor":sensor_mod,
        "homeassistant.components.binary_sensor":binary_mod,
        "homeassistant.components.update":update_mod,
        "homeassistant.helpers.entity":entity_mod,
        "homeassistant.helpers.device_registry":device_registry,
        "homeassistant":ha,"homeassistant.config_entries":config_entries,
        "homeassistant.core":core,"homeassistant.exceptions":exceptions,
        "homeassistant.helpers":helpers,
        "homeassistant.helpers.aiohttp_client":aiohttp_client,
        "homeassistant.helpers.update_coordinator":updates,
        "aiohttp":aiohttp,
    }

class Task3(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.module_patch=patch.dict(sys.modules,stubs())
        cls.module_patch.start()
        cls.client=importlib.import_module("custom_components.energy_meter_ha_fu.client")
        cls.coordinator=importlib.import_module("custom_components.energy_meter_ha_fu.coordinator")
        cls.integrate=importlib.import_module("custom_components.energy_meter_ha_fu")
        cls.sensor=importlib.import_module("custom_components.energy_meter_ha_fu.sensor")
        cls.binary_sensor=importlib.import_module("custom_components.energy_meter_ha_fu.binary_sensor")
        cls.release=importlib.import_module("custom_components.energy_meter_ha_fu.release")
        cls.update=importlib.import_module("custom_components.energy_meter_ha_fu.update")
    @classmethod
    def tearDownClass(cls):
        for name in (
            "custom_components.energy_meter_ha_fu.update",
            "custom_components.energy_meter_ha_fu.release",
            "custom_components.energy_meter_ha_fu.sensor",
            "custom_components.energy_meter_ha_fu.binary_sensor",
            "custom_components.energy_meter_ha_fu.client",
            "custom_components.energy_meter_ha_fu.coordinator",
            "custom_components.energy_meter_ha_fu",
        ):
            sys.modules.pop(name,None)
        cls.module_patch.stop()
    def client_for(self, **responses):
        session=FakeSession(responses)
        return self.client.EnergyMeterClient(session,"http://meter.local",timeout=0.02),session
    def test_packaged_metadata_matches_canonical(self):
        packaged=ROOT/"custom_components"/"energy_meter_ha_fu"/"measurement_schema.json"
        canonical=ROOT/"home-assistant"/"measurement_schema.json"
        self.assertEqual(json.loads(packaged.read_text("utf-8")),
                         json.loads(canonical.read_text("utf-8")))
        self.assertEqual(len(self.sensor.SENSOR_FIELDS),18)

    def test_gateway_connectivity_stays_available_when_gateway_fails(self):
        class Coordinator:
            last_update_success=True
        coord=Coordinator()
        entity=self.binary_sensor.EnergyMeterGatewayConnectivity(
            coord,"02:40:07:34:43:33")
        self.assertTrue(entity.available)
        self.assertTrue(entity.is_on)
        self.assertEqual(entity._attr_device_class,"connectivity")
        self.assertEqual(entity._attr_entity_category,"diagnostic")
        self.assertEqual(entity._attr_unique_id,"energy_meter_ha_fu_024007344333_gateway_connection")
        coord.last_update_success=False
        self.assertTrue(entity.available)
        self.assertFalse(entity.is_on)
        coord.last_update_success=True
        self.assertTrue(entity.is_on)

    def test_initial_sensor_generation_and_units(self):
        client,_=self.client_for(
            info=fixture("info"),devices=fixture("devices"),
            measurements=fixture("measurements"))
        coord=self.coordinator.EnergyMeterCoordinator(object(),client,entry_id="sensor-test")
        asyncio.run(coord.async_refresh())
        class Hass:
            data={"energy_meter_ha_fu":{"test":coord}}
            def async_create_task(self,coro,*args):
                return asyncio.create_task(coro)
        class Entry:
            entry_id="test"
            data={"mac":"02:40:07:34:43:33","host":"http://meter.local"}
            def async_on_unload(self,unsubscribe):self.unsubscribe=unsubscribe
        entities=[]
        async def go():
            await self.sensor.async_setup_entry(Hass(),Entry(),entities.extend)
        asyncio.run(go())
        self.assertEqual(len(entities),38)
        self.assertEqual(len({entity._attr_unique_id for entity in entities}),38)
        self.assertGreaterEqual(len(self.sensor.dr.async_get(Hass()).created),1)
        self.assertEqual(self.sensor.dr.async_get(Hass()).created[-1]["identifiers"],
                         {("energy_meter_ha_fu","02:40:07:34:43:33")})
        selected=next(e for e in entities if getattr(e,"_device_id",None)=="m1" and e._field_name=="energy_import_kwh")
        self.assertEqual(selected.entity_description.native_unit_of_measurement,"kWh")
        self.assertEqual(selected.entity_description.state_class,"total_increasing")
        self.assertEqual(selected.entity_description.device_class,"energy")
        self.assertTrue(selected.entity_description.entity_registry_enabled_default)
        self.assertEqual(selected.native_value,1.25)
        self.assertTrue(selected.available)
        self.assertIn("024007344333", selected._attr_unique_id)
        self.assertEqual(selected._attr_device_info["identifiers"],
                         {("energy_meter_ha_fu","02:40:07:34:43:33_m1")})
        self.assertEqual(selected._attr_device_info["via_device_id"], "gateway-registry-id")
        self.assertIn("024007344333 M01", selected._attr_device_info["name"])
        self.assertEqual(selected._attr_suggested_object_id, "energy_meter_024007344333_m01_energy_import_kwh")

    def test_dynamic_add_remove_and_reconfigure(self):
        client,_=self.client_for(info=fixture("info"),devices=fixture("devices"),
                                 measurements=fixture("measurements"))
        coord=self.coordinator.EnergyMeterCoordinator(object(),client,entry_id="dynamic")
        removed=[]
        class Hass:
            data={"energy_meter_ha_fu":{"dynamic":coord}}
            def async_create_task(self,coro,*args):return asyncio.create_task(coro)
        class Entry:
            entry_id="dynamic"
            data={"mac":"02:40:07:34:43:33","host":"http://meter.local"}
            def async_on_unload(self,unsubscribe):self.unsubscribe=unsubscribe
        created=[]
        async def go():
            await coord.async_refresh()
            await self.sensor.async_setup_entry(Hass(),Entry(),created.extend)
            self.assertEqual(len(created),38)
            # Add fifth slot, equivalent to a newly configured Modbus meter.
            new_device=dict(coord.devices["m1"],device_id="m5",slot=5,
                            slave_id=5,name="New WS100")
            coord.devices["m5"]=new_device
            coord.data["devices"].append(dict(coord.data["devices"][0],
                                                 device_id="m5",slave_id=5))
            for listener in coord.listeners:listener()
            await asyncio.sleep(0)
            await asyncio.sleep(0)
            self.assertEqual(len(created),47)
            self.assertEqual(len({e._attr_unique_id for e in created}),47)
            # A removed slot yields no active values, even if an old cache remains.
            del coord.devices["m5"]
            for listener in coord.listeners:listener()
            await asyncio.sleep(0)
            await asyncio.sleep(0)
            new_entity=next(e for e in created if getattr(e,"_device_id",None)=="m5")
            self.assertIsNone(new_entity.native_value)
            self.assertFalse(new_entity.available)
            # A configured slot changing slave address keeps the unique IDs.
            coord.devices["m1"]=dict(coord.devices["m1"],slave_id=12)
            coord.data["devices"][0]["slave_id"]=12
            for listener in coord.listeners:listener()
            await asyncio.sleep(0)
            await asyncio.sleep(0)
            first=next(e for e in created if getattr(e,"_device_id",None)=="m1")
            self.assertEqual(first._slave_id,12)
        asyncio.run(go())

    def test_scale_to_32_slaves_and_stable_identifiers(self):
        client,_=self.client_for(info=fixture("info"),devices=fixture("devices"),
                                 measurements=fixture("measurements"))
        coord=self.coordinator.EnergyMeterCoordinator(object(),client,entry_id="scale")
        asyncio.run(coord.async_refresh())
        coord.devices.clear()
        measurements=[]
        for slot in range(1,33):
            base=dict(fixture("devices")["devices"][0])
            base.update(device_id=f"m{slot}",slot=slot,slave_id=slot,
                        name=f"WS100 meter {slot}")
            coord.devices[base["device_id"]]=base
            fields=fixture("measurements")["devices"][0]["fields"]
            measurements.append({"device_id":base["device_id"],
                                 "slave_id":slot,"fields":fields})
        coord.data={"devices":measurements}
        manager=self.sensor.MeterSensorRegistry(coord,"02:40:07:34:43:33",lambda entities:all_entities.extend(entities))
        all_entities=[]
        async def go():
            await manager.async_reconcile()
            self.assertEqual(len(all_entities),288)
            self.assertEqual(len({entity._attr_unique_id for entity in all_entities}),288)
            original=all_entities[0]._attr_unique_id
            coord.devices["m1"]["name"]="Renamed meter"
            await manager.async_reconcile()
            self.assertEqual(len(all_entities),288)
            self.assertEqual(all_entities[0]._attr_unique_id,original)
            coord.devices["m1"]["enabled"]=False
            await manager.async_reconcile()
            self.assertEqual(len(manager._active),279)
        asyncio.run(go())

    def test_bidirectional_ws100_energy_as_two_independent_counters(self):
        client,_=self.client_for(
            info=fixture("info"),devices=fixture("devices"),
            measurements=fixture("measurements"))
        coord=self.coordinator.EnergyMeterCoordinator(object(),client,entry_id="energy")
        asyncio.run(coord.async_refresh())
        device=coord.devices["m1"]
        imported=self.sensor.EnergyMeterSensor(coord,"02:40:07:34:43:33",device,"energy_import_kwh")
        exported=self.sensor.EnergyMeterSensor(coord,"02:40:07:34:43:33",device,"energy_export_kwh")
        self.assertNotEqual(imported._attr_unique_id,exported._attr_unique_id)
        self.assertEqual(imported.entity_description.native_unit_of_measurement,"kWh")
        self.assertEqual(exported.entity_description.native_unit_of_measurement,"kWh")
        self.assertEqual(imported.entity_description.state_class,"total_increasing")
        self.assertEqual(exported.entity_description.state_class,"total_increasing")
        self.assertEqual(imported.native_value,1.25)
        self.assertEqual(exported.native_value,0.0)
        # Reversed instantaneous active power must not swap the independent
        # cumulative import/export registers or invent counter increments.
        data=coord.data["devices"][0]["fields"]
        data["active_power_w"]["value"]=-350.0
        data["energy_import_kwh"]["value"]=10.0
        data["energy_export_kwh"]["value"]=5.0
        self.assertEqual(imported.native_value,10.0)
        self.assertEqual(exported.native_value,5.0)
        power=self.sensor.EnergyMeterSensor(coord,"02:40:07:34:43:33",device,"active_power_w")
        self.assertEqual(power.native_value,-350.0)
        self.assertEqual(power.entity_description.state_class,"measurement")
        # A meter-reset or reconnect with status unknown must not fill zeros.
        data["energy_import_kwh"].update(value=None,status="unknown",age_ms=None)
        self.assertIsNone(imported.native_value)
        self.assertFalse(imported.available)
        self.assertEqual(exported.native_value,5.0)

    def test_candidate_energy_direction_never_auto_validated(self):
        client,_=self.client_for(
            info=fixture("info"),devices=fixture("devices"),
            measurements=fixture("measurements"))
        coord=self.coordinator.EnergyMeterCoordinator(object(),client,entry_id="candidate")
        asyncio.run(coord.async_refresh())
        device=coord.devices["m3"]
        for field in ("energy_import_candidate_kwh","energy_export_candidate_kwh"):
            candidate=self.sensor.EnergyMeterSensor(
                coord,"02:40:07:34:43:33",device,field)
            self.assertTrue(candidate.entity_description.entity_registry_enabled_default)
            self.assertEqual(candidate.entity_description.state_class, self.sensor.SensorStateClass.TOTAL_INCREASING)
            self.assertEqual(candidate.entity_description.device_class,"energy")
            self.assertEqual(candidate.entity_description.native_unit_of_measurement,"kWh")
        for field in ("active_power_candidate_w","current_candidate_a"):
            candidate=self.sensor.EnergyMeterSensor(
                coord,"02:40:07:34:43:33",device,field)
            self.assertTrue(candidate.entity_description.entity_registry_enabled_default)

    def test_energy_state_class_and_candidates_disabled_by_default(self):
        meta=self.sensor.SENSOR_FIELDS
        self.assertEqual(len(meta),18)
        for key in meta:
            description=self.sensor._description(key)
            self.assertEqual(description.native_unit_of_measurement,meta[key]["unit"])
            self.assertEqual(description.device_class,meta[key]["device_class"])
            if meta[key]["verification"]=="provisional":
                self.assertTrue(description.entity_registry_enabled_default)
                if meta[key]["device_class"]=="energy":
                    self.assertEqual(description.state_class, self.sensor.SensorStateClass.TOTAL_INCREASING)
            if meta[key]["device_class"]=="energy":
                self.assertEqual(str(description.state_class), str(self.sensor.SensorStateClass.TOTAL_INCREASING))

    def test_sensor_stale_unavailable_not_zero(self):
        client,_=self.client_for(
            info=fixture("info"),devices=fixture("devices"),
            measurements=fixture("measurements_stale"))
        coord=self.coordinator.EnergyMeterCoordinator(object(),client,entry_id="sensor-stale")
        asyncio.run(coord.async_refresh())
        device=coord.devices["m1"]
        stale=self.sensor.EnergyMeterSensor(coord,"02:40:07:34:43:33",device,"active_power_w")
        valid_zero=self.sensor.EnergyMeterSensor(coord,"02:40:07:34:43:33",device,"energy_export_kwh")
        self.assertFalse(stale.available)
        self.assertIsNone(stale.native_value)
        self.assertTrue(valid_zero.available)
        self.assertEqual(valid_zero.native_value,0.0)
        coord.last_update_success=False
        self.assertFalse(valid_zero.available)
        self.assertIsNone(valid_zero.native_value)

    def test_release_semver_and_installed_firmware(self):
        r=self.release
        self.assertEqual(r.installed_version("EM-HA-FU-1.3.4-ota"),"v1.3.4")
        self.assertTrue(r.parse_version("v1.10.0")>r.parse_version("v1.9.9"))
        with self.assertRaises(r.FirmwareReleaseError):
            r.parse_version("v1.4.0-rc1")
        with self.assertRaises(r.FirmwareReleaseError):
            r.installed_version("untrusted-firmware")

    @staticmethod
    def _release_fixture(tag="v1.4.0"):
        return {
            "tag_name":tag,"draft":False,"prerelease":False,
            "html_url":f"https://github.com/dayaftereh/energy-meter-ha-fu/releases/tag/{tag}",
            "body":"Signed release notes",
            "assets":[{
                "name":f"energy-meter-ha-fu-{tag}-ota.ota",
                "size":50000,
                "digest":"sha256:"+"a"*64,
                "browser_download_url":f"https://github.com/dayaftereh/energy-meter-ha-fu/releases/download/{tag}/energy-meter-ha-fu-{tag}-ota.ota",
            }]
        }

    def test_release_selects_only_correct_signed_asset(self):
        good=self.release.resolve_release(self._release_fixture())
        self.assertEqual(good["version"],"v1.4.0")
        self.assertTrue(self.release.is_upgrade(good,"v1.3.4"))
        self.assertFalse(self.release.is_upgrade(good,"v1.5.0"))
        missing=self._release_fixture()
        missing["assets"]=[]
        with self.assertRaises(self.release.FirmwareReleaseError):
            self.release.resolve_release(missing)
        wrong=self._release_fixture()
        wrong["assets"][0]["browser_download_url"]="https://evil.example/unsigned.ota"
        with self.assertRaises(self.release.FirmwareReleaseError):
            self.release.resolve_release(wrong)
        bad=self._release_fixture()
        bad["prerelease"]=True
        with self.assertRaises(self.release.FirmwareReleaseError):
            self.release.resolve_release(bad)
        mismatch=self._release_fixture()
        mismatch["assets"][0]["size"]=9000000
        with self.assertRaises(self.release.FirmwareReleaseError):
            self.release.resolve_release(mismatch)

    def test_no_stable_github_release_is_no_update(self):
        session=FakeSession({"https://api.github.com/repos/dayaftereh/energy-meter-ha-fu/releases/latest":FakeResponse(status=404)})
        # FakeSession uses path splitting, so default metadata route is all URL.
        client=self.release.ReleaseClient(session)
        async def go():
            self.assertIsNone(await client.latest())
        asyncio.run(go())

    def test_ota_download_sha256_and_redirect_restrictions(self):
        import hashlib
        release=self.release.resolve_release(self._release_fixture())
        image=b"A" * (16384+256)
        release["asset_size"]=len(image)
        release["sha256"]="sha256:"+hashlib.sha256(image).hexdigest()
        class Content:
            def __init__(self,data):self.data=data
            async def iter_chunked(self,size):
                yield self.data
        class DownloadResponse(FakeResponse):
            def __init__(self,data, url):
                super().__init__(status=200)
                self.url=url
                self.content_length=len(data)
                self.content=Content(data)
        class DownloadSession:
            def __init__(self,response):self.response=response
            def get(self,url,**kwargs):return self.response
        async def go():
            client=self.release.ReleaseClient(
                DownloadSession(DownloadResponse(
                    image,"https://release-assets.githubusercontent.com/downloads/file.ota")))
            self.assertEqual(await client.download(release),image)
            wrong=dict(release,sha256="sha256:"+"0"*64)
            with self.assertRaises(self.release.FirmwareReleaseError):
                await client.download(wrong)
            evil=self.release.ReleaseClient(
                DownloadSession(DownloadResponse(
                    image,"https://attacker.example/file.ota")))
            with self.assertRaises(self.release.FirmwareReleaseError):
                await evil.download(release)
            oversize=self.release.ReleaseClient(
                DownloadSession(DownloadResponse(
                    b"B"*(self.release.MAX_OTA_BYTES+1),
                    "https://release-assets.githubusercontent.com/file")))
            with self.assertRaises(self.release.FirmwareReleaseError):
                await oversize.download(release)
        asyncio.run(go())

    def test_update_entity_manual_signed_install_only(self):
        class Entry:
            data={"mac":"02:40:07:34:43:33","host":"http://192.0.2.10"}
        coordinator=types.SimpleNamespace(info={"firmware":"EM-HA-FU-1.3.4-ota"})
        entity=self.update.EnergyMeterFirmwareUpdate(Entry(),coordinator,object())
        self.assertEqual(entity._attr_installed_version,"v1.3.4")
        self.assertEqual(entity._attr_latest_version,"v1.3.4")
        self.assertEqual(entity._attr_supported_features,self.update.UpdateEntityFeature.INSTALL)
        async def latest():return self.release.resolve_release(self._release_fixture())
        entity.client.latest=latest
        asyncio.run(entity.async_update())
        self.assertEqual(entity._attr_latest_version,"v1.4.0")
        self.assertTrue(entity.version_is_newer("v1.10.0","v1.9.9"))
        # Firmware transfer remains only in an explicitly invoked async_install;
        # fake client verifies that no automatic install happened during update.
        operations=[]
        async def download(release):
            operations.append(("download", release["version"]))
            return b"signed-fixture"
        async def upload(host, package, version):
            operations.append(("upload", host, version))
        entity.client.download=download
        entity.client.upload=upload
        self.assertEqual(operations,[])
        asyncio.run(entity.async_install(None,False))
        self.assertEqual(operations[0],("download","v1.4.0"))
        self.assertEqual(operations[1],("upload","http://192.0.2.10","v1.4.0"))
        with self.assertRaises(sys.modules["homeassistant.exceptions"].HomeAssistantError):
            asyncio.run(entity.async_install("v1.5.0",False))
        async def not_available():return None
        entity.client.latest=not_available
        asyncio.run(entity.async_update())
        self.assertEqual(entity._attr_latest_version,"v1.3.4")
        self.assertIsNone(entity._attr_release_url)

    def test_client_read_all_three_endpoints(self):
        client,session=self.client_for(
            info=fixture("info"),devices=fixture("devices"),
            measurements=fixture("measurements"))
        async def go():
            self.assertEqual((await client.async_info())["api_version"],1)
            self.assertEqual(len((await client.async_devices())["devices"]),4)
            self.assertEqual(len((await client.async_measurements())["devices"]),4)
        asyncio.run(go())
        self.assertEqual(session.paths,[
            "http://meter.local/api/v1/info",
            "http://meter.local/api/v1/devices",
            "http://meter.local/api/v1/measurements",
        ])
    def test_no_extra_modbus_access(self):
        client,session=self.client_for(
            devices=fixture("devices"),info=fixture("info"),
            measurements=fixture("measurements"))
        coordinator=self.coordinator.EnergyMeterCoordinator(object(),client,entry_id="test")
        async def go():
            for _ in range(5):await coordinator.async_refresh()
        asyncio.run(go())
        # Inventory and gateway metadata refresh together every fourth cycle
        self.assertEqual(len(session.paths),9)
        self.assertEqual(session.paths.count("http://meter.local/api/v1/devices"),2)
        self.assertEqual(session.paths.count("http://meter.local/api/v1/info"),2)
        self.assertEqual(session.paths.count("http://meter.local/api/v1/measurements"),5)
        self.assertEqual(coordinator.update_interval.total_seconds(),15)
        self.assertEqual(coordinator.reading("m1","active_power_w"),2.5)
        self.assertEqual(len(coordinator.devices),4)
    def test_unknown_stale_never_zero(self):
        client,_=self.client_for(
            info=fixture("info"),devices=fixture("devices"),
            measurements=fixture("measurements_stale"))
        coord=self.coordinator.EnergyMeterCoordinator(object(),client,entry_id="a")
        asyncio.run(coord.async_refresh())
        self.assertIsNone(coord.reading("m1","active_power_w"))
        self.assertIsNone(coord.reading("m3","voltage_candidate_v"))
        self.assertEqual(coord.reading("m1","energy_export_kwh"),0.0)
        self.assertIsNone(coord.reading("not-present","active_power_w"))
    def test_offline_then_reconnect(self):
        client,_=self.client_for(
            info=fixture("info"),devices=fixture("devices"),
            measurements=[OSError("cable disconnected"),fixture("measurements")])
        coord=self.coordinator.EnergyMeterCoordinator(object(),client,entry_id="b")
        async def go():
            with self.assertRaises(self.coordinator.UpdateFailed):
                await coord.async_refresh()
            self.assertFalse(coord.last_update_success)
            self.assertEqual(coord.update_interval.total_seconds(),15)
            self.assertIsNone(coord.reading("m1","active_power_w"))
            await coord.async_refresh()
            self.assertTrue(coord.last_update_success)
            self.assertEqual(coord.update_interval.total_seconds(),15)
            self.assertEqual(coord.reading("m1","active_power_w"),2.5)
        asyncio.run(go())
    def test_exponential_backoff_and_recovery(self):
        client,_=self.client_for(
            info=fixture("info"), devices=fixture("devices"),
            measurements=[OSError("down"),OSError("down"),OSError("down"),
                          OSError("down"),fixture("measurements")])
        coord=self.coordinator.EnergyMeterCoordinator(object(),client,entry_id="retry")
        async def go():
            for interval in (15,30,60,120):
                with self.assertRaises(self.coordinator.UpdateFailed):
                    await coord.async_refresh()
                self.assertEqual(coord.update_interval.total_seconds(),interval)
            await coord.async_refresh()
            self.assertEqual(coord.update_interval.total_seconds(),15)
            self.assertTrue(coord.last_update_success)
            self.assertEqual(coord.reading("m1","active_power_w"),2.5)
        asyncio.run(go())
    def test_timeout(self):
        client,_=self.client_for(measurements=FakeResponse(fixture("measurements"),delay=.05))
        with self.assertRaises(self.client.EnergyMeterConnectionError):
            asyncio.run(client.async_measurements())
    def test_invalid_json_body(self):
        client,_=self.client_for(measurements=FakeResponse(["not","object"]))
        with self.assertRaises(self.client.EnergyMeterApiError):
            asyncio.run(client.async_measurements())
    def test_http_error(self):
        client,_=self.client_for(measurements=FakeResponse({},status=500))
        with self.assertRaises(self.client.EnergyMeterApiError):
            asyncio.run(client.async_measurements())
    def test_wrong_version(self):
        bad=dict(fixture("measurements"),api_version=2)
        client,_=self.client_for(measurements=bad)
        with self.assertRaises(self.client.EnergyMeterApiError):
            asyncio.run(client.async_measurements())
    def test_negative_cumulative_energy_unavailable(self):
        value=fixture("measurements")
        value["devices"][0]["fields"]["energy_import_kwh"]["value"]=-10.0
        client,_=self.client_for(info=fixture("info"),devices=fixture("devices"),
                                 measurements=value)
        coord=self.coordinator.EnergyMeterCoordinator(object(),client,entry_id="signed")
        asyncio.run(coord.async_refresh())
        sensor=self.sensor.EnergyMeterSensor(coord,"02:40:07:34:43:33",
                                            coord.devices["m1"],"energy_import_kwh")
        self.assertIsNone(sensor.native_value)
        self.assertFalse(sensor.available)

    def test_nonfinite_value_rejected(self):
        for invalid in (float("nan"),float("inf"),float("-inf")):
            with self.subTest(value=str(invalid)):
                value=fixture("measurements")
                value["devices"][0]["fields"]["active_power_w"]["value"]=invalid
                client,_=self.client_for(measurements=value)
                with self.assertRaises(self.client.EnergyMeterApiError):
                    asyncio.run(client.async_measurements())

    def test_bad_field_value(self):
        bad=fixture("measurements")
        bad["devices"][0]["fields"]["active_power_w"]["value"]="NaN"
        client,_=self.client_for(measurements=bad)
        with self.assertRaises(self.client.EnergyMeterApiError):
            asyncio.run(client.async_measurements())
    def test_bad_device_duplicates(self):
        bad=fixture("devices")
        bad["devices"].append(dict(bad["devices"][0]))
        client,_=self.client_for(devices=bad)
        with self.assertRaises(self.client.EnergyMeterApiError):
            asyncio.run(client.async_devices())
    def test_lifecycle_and_retryable_startup(self):
        class ConfigEntries:
            async def async_forward_entry_setups(self, entry, platforms):
                assert platforms == ["sensor", "binary_sensor", "update"]
            async def async_unload_platforms(self, entry, platforms):
                assert platforms == ["sensor", "binary_sensor", "update"]
                return True
        class Hass:
            def __init__(self):
                self.data={}
                self.config_entries=ConfigEntries()
        class Entry:
            entry_id="test"
            data={"host":"http://meter.local","mac":"02:40:07:34:43:33"}
        hass=Hass()
        session=FakeSession({"info":fixture("info"),"devices":fixture("devices"),
                             "measurements":fixture("measurements")})
        with patch("homeassistant.helpers.aiohttp_client.async_get_clientsession",return_value=session):
            # __init__ imported a direct helper binding.
            with patch.object(self.integrate,"async_get_clientsession",return_value=session):
                async def run():
                    self.assertTrue(await self.integrate.async_setup(hass,{}))
                    self.assertTrue(await self.integrate.async_setup_entry(hass,Entry()))
                    self.assertIsInstance(hass.data["energy_meter_ha_fu"]["test"],self.coordinator.EnergyMeterCoordinator)
                    self.assertTrue(await self.integrate.async_unload_entry(hass,Entry()))
                    self.assertFalse(hass.data)
                asyncio.run(run())
        offline=FakeSession({"info":OSError("offline"),"devices":fixture("devices")})
        with patch.object(self.integrate,"async_get_clientsession",return_value=offline):
            with self.assertRaises(sys.modules["homeassistant.exceptions"].ConfigEntryNotReady):
                asyncio.run(self.integrate.async_setup_entry(Hass(),Entry()))

if __name__=="__main__":
    unittest.main(verbosity=2)
