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
            except UpdateFailed:
                self.last_update_success=False
                raise
        async def async_config_entry_first_refresh(self):
            await self.async_refresh()
    updates.UpdateFailed=UpdateFailed
    updates.DataUpdateCoordinator=DataUpdateCoordinator
    aiohttp=types.ModuleType("aiohttp")
    aiohttp.ClientSession=object
    aiohttp.ClientError=type("ClientError",(Exception,),{})
    ha.config_entries=config_entries
    return {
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
    @classmethod
    def tearDownClass(cls):
        for name in (
            "custom_components.energy_meter_ha_fu.client",
            "custom_components.energy_meter_ha_fu.coordinator",
            "custom_components.energy_meter_ha_fu",
        ):
            sys.modules.pop(name,None)
        cls.module_patch.stop()
    def client_for(self, **responses):
        session=FakeSession(responses)
        return self.client.EnergyMeterClient(session,"http://meter.local",timeout=0.02),session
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
        # device list fetched first and fifth cycles; firmware info only once
        self.assertEqual(len(session.paths),8)
        self.assertEqual(session.paths.count("http://meter.local/api/v1/devices"),2)
        self.assertEqual(session.paths.count("http://meter.local/api/v1/info"),1)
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
        class Hass:
            def __init__(self):self.data={}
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
