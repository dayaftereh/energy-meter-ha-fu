#!/usr/bin/env python3
"""Offline structural and mocked config-flow tests, no Home Assistant installed."""
import asyncio
import importlib
import json
from pathlib import Path
import sys
import types
import unittest
from unittest.mock import patch

ROOT=Path(__file__).resolve().parents[2]
COMP=ROOT/"custom_components"/"energy_meter_ha_fu"
FIX=ROOT/"home-assistant"/"tests"/"fixtures"
INFO=json.loads((FIX/"info.json").read_text("utf-8"))
NETWORK={"mac":"02:40:07:34:43:33","connected":True,"mode":"dhcp"}

def load_helpers():
    # Load the pure helper directly without triggering the HA integration __init__.
    import importlib.util
    spec=importlib.util.spec_from_file_location("unit_discovery_helper",COMP/"discovery.py")
    mod=importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod

class Structure(unittest.TestCase):
    def test_manifest(self):
        manifest=json.loads((COMP/"manifest.json").read_text("utf-8"))
        self.assertEqual(manifest["domain"],"energy_meter_ha_fu")
        self.assertTrue(manifest["config_flow"])
        self.assertEqual(manifest["iot_class"],"local_polling")
        self.assertEqual(manifest["version"],"0.3.3")
        self.assertEqual(manifest["requirements"],[])
    def test_hacs_root_layout(self):
        self.assertTrue((ROOT/"custom_components"/"energy_meter_ha_fu"/"__init__.py").exists())
        self.assertTrue((COMP/"config_flow.py").exists())
        self.assertFalse((ROOT/"home-assistant"/"custom_components"/"energy_meter_ha_fu"/"__init__.py").exists())
    def test_translations(self):
        original=json.loads((COMP/"strings.json").read_text("utf-8"))
        for language in ("de","en"):
            translated=json.loads((COMP/"translations"/(language+".json")).read_text("utf-8"))
            self.assertEqual(set(translated["config"]["error"]),set(original["config"]["error"]))
            self.assertEqual(set(translated["config"]["step"]),set(original["config"]["step"]))
    def test_manifest_semver_033(self):
        manifest=json.loads((COMP/"manifest.json").read_text("utf-8"))
        self.assertEqual(manifest["version"],"0.3.3")

    def test_sensor_i18n_keys(self):
        names = ("voltage_v", "current_a", "active_power_w",
                 "reactive_power_var", "apparent_power_va", "power_factor",
                 "frequency_hz", "energy_import_kwh", "energy_export_kwh",
                 "gateway_ip", "gateway_mac")
        for path in (COMP / "strings.json", COMP / "translations/de.json",
                     COMP / "translations/en.json"):
            translations = json.loads(path.read_text("utf-8"))["entity"]["sensor"]
            self.assertEqual(set(translations), set(names))
            self.assertTrue(all(translations[k]["name"] for k in names))
        de = json.loads((COMP / "translations/de.json").read_text("utf-8"))
        self.assertEqual(de["entity"]["sensor"]["voltage_v"]["name"], "Spannung")

    def test_address_normalization(self):
        helper=load_helpers()
        self.assertEqual(helper.normalize_address("192.168.5.200"),"http://192.168.5.200")
        self.assertEqual(helper.normalize_address("HTTP://Example.local:80/"),"http://example.local")
        self.assertEqual(helper.normalize_address("http://[fe80::1]:8080"),"http://[fe80::1]:8080")
    def test_reject_unsafe_address(self):
        helper=load_helpers()
        for value in ("https://example.com","http://user:pw@example.com",
                      "127.0.0.1/any","http://host/?x=1","host with spaces",
                      "ftp://test","http://localhost:999999"):
            with self.subTest(value=value),self.assertRaises(ValueError):
                helper.normalize_address(value)
    def test_stable_mac_identity(self):
        helper=load_helpers()
        mac=helper.identify_gateway(INFO,NETWORK)
        self.assertEqual(mac,"02:40:07:34:43:33")
        changed=dict(INFO,ip="192.0.2.99")
        self.assertEqual(helper.identify_gateway(changed,NETWORK),mac)
    def test_reject_wrong_device(self):
        helper=load_helpers()
        with self.assertRaises(helper.InvalidGateway):
            helper.identify_gateway(dict(INFO,api_version=2),NETWORK)
        with self.assertRaises(helper.InvalidGateway):
            helper.identify_gateway(dict(INFO,firmware="not-energy-meter"),NETWORK)
        with self.assertRaises(helper.InvalidGateway):
            helper.identify_gateway(INFO,{"mac":"invalid"})

def install_stub_modules():
    """Expose just enough HA, vol and aiohttp to execute config flow offline."""
    fake_config_entries=types.ModuleType("homeassistant.config_entries")
    class ConfigFlow:
        def __init__(self):
            self.context={}
        def async_abort(self,**kwargs):
            return {"type":"abort",**kwargs}
        def __init_subclass__(cls, **kwargs):
            cls.DOMAIN=kwargs.pop("domain",None)
            return super().__init_subclass__(**kwargs)
        async def async_set_unique_id(self, value):
            self.unique_id=value
        def _abort_if_unique_id_configured(self, **kwargs):
            if getattr(self,"already_configured",False):
                raise ValueError("already_configured")
            self.updated=kwargs
        def async_create_entry(self, **kwargs):
            return {"type":"create_entry",**kwargs}
        def async_show_form(self, **kwargs):
            return {"type":"form",**kwargs}
    fake_config_entries.ConfigFlow=ConfigFlow
    fake_config_entries.ConfigFlowResult=dict
    fake_config_entries.ConfigEntry=object
    zeroconf=types.ModuleType("homeassistant.helpers.service_info.zeroconf")
    class ZeroconfServiceInfo:
        def __init__(self,host,port=80):
            self.host=host
            self.port=port
    zeroconf.ZeroconfServiceInfo=ZeroconfServiceInfo
    components=types.ModuleType("homeassistant.components")
    fake_core=types.ModuleType("homeassistant.core")
    fake_core.HomeAssistant=object
    exceptions=types.ModuleType("homeassistant.exceptions")
    exceptions.ConfigEntryNotReady=type("ConfigEntryNotReady",(Exception,),{})
    updates=types.ModuleType("homeassistant.helpers.update_coordinator")
    class UpdateFailed(Exception):pass
    class DataUpdateCoordinator:
        def __class_getitem__(cls, value):return cls
        def __init__(self,*args,**kwargs):pass
    updates.UpdateFailed=UpdateFailed
    updates.DataUpdateCoordinator=DataUpdateCoordinator
    ha=types.ModuleType("homeassistant")
    ha.config_entries=fake_config_entries
    fake_helpers=types.ModuleType("homeassistant.helpers")
    fake_aiohttp_client=types.ModuleType("homeassistant.helpers.aiohttp_client")
    fake_aiohttp_client.async_get_clientsession=lambda _: object()
    fake_aiohttp=types.ModuleType("aiohttp")
    fake_aiohttp.ClientError=type("ClientError",(Exception,),{})
    fake_vol=types.ModuleType("voluptuous")
    fake_vol.Required=lambda value,default=None: (value,default)
    fake_vol.Schema=lambda schema: schema
    return {
        "homeassistant":ha,"homeassistant.config_entries":fake_config_entries,
        "homeassistant.components":components,
        "homeassistant.components.zeroconf":types.ModuleType("homeassistant.components.zeroconf"),
        "homeassistant.helpers.service_info":types.ModuleType("homeassistant.helpers.service_info"),
        "homeassistant.helpers.service_info.zeroconf":zeroconf,
        "homeassistant.core":fake_core,"homeassistant.exceptions":exceptions,
        "homeassistant.helpers":fake_helpers,
        "homeassistant.helpers.update_coordinator":updates,
        "homeassistant.helpers.aiohttp_client":fake_aiohttp_client,
        "aiohttp":fake_aiohttp,"voluptuous":fake_vol,
    }

class MockedFlow(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        sys.path.insert(0,str(ROOT))
        cls.stub_patch=patch.dict(sys.modules,install_stub_modules())
        cls.stub_patch.start()
        cls.module=importlib.import_module("custom_components.energy_meter_ha_fu.config_flow")
        cls.integration=importlib.import_module("custom_components.energy_meter_ha_fu")
    @classmethod
    def tearDownClass(cls):
        for name in ("custom_components.energy_meter_ha_fu.config_flow",
                     "custom_components.energy_meter_ha_fu"):
            sys.modules.pop(name,None)
        cls.stub_patch.stop()
    def test_initial_form(self):
        flow=self.module.EnergyMeterConfigFlow()
        out=asyncio.run(flow.async_step_user())
        self.assertEqual(out["type"],"form")
        self.assertEqual(out["step_id"],"user")
    def test_successful_manual_flow(self):
        flow=self.module.EnergyMeterConfigFlow()
        flow.hass=object()
        async def fetch(session,url):
            return NETWORK if url.endswith("/network") else INFO
        with patch.object(flow,"_fetch_json",side_effect=fetch):
            result=asyncio.run(flow.async_step_user({"host":"192.168.5.200"}))
        self.assertEqual(result["type"],"create_entry")
        self.assertEqual(result["data"]["mac"],NETWORK["mac"])
        self.assertEqual(result["data"]["host"],"http://192.168.5.200")
        self.assertEqual(flow.unique_id,NETWORK["mac"])
    def test_unreachable_gateway(self):
        flow=self.module.EnergyMeterConfigFlow()
        flow.hass=object()
        async def fail(session,url):
            raise OSError("offline")
        with patch.object(flow,"_fetch_json",side_effect=fail):
            result=asyncio.run(flow.async_step_user({"host":"192.168.5.200"}))
        self.assertEqual(result["errors"]["base"],"cannot_connect")
    def test_wrong_device(self):
        flow=self.module.EnergyMeterConfigFlow()
        flow.hass=object()
        async def fetch(session,url):
            return NETWORK if url.endswith("/network") else dict(INFO,api_version=99)
        with patch.object(flow,"_fetch_json",side_effect=fetch):
            result=asyncio.run(flow.async_step_user({"host":"192.168.5.200"}))
        self.assertEqual(result["errors"]["base"],"invalid_device")
    def test_zeroconf_confirmation_and_host_from_discovery(self):
        flow=self.module.EnergyMeterConfigFlow()
        flow.hass=object()
        async def fetch(session,url):
            return NETWORK if url.endswith("/network") else INFO
        discovery=self.module.ZeroconfServiceInfo("192.0.2.10",80)
        with patch.object(flow,"_fetch_json",side_effect=fetch):
            form=asyncio.run(flow.async_step_zeroconf(discovery))
        self.assertEqual(form["type"],"form")
        self.assertEqual(form["step_id"],"zeroconf_confirm")
        self.assertEqual(form["description_placeholders"], {"name": "Energy Meter "+NETWORK["mac"].upper()})
        for path in (COMP/"strings.json", COMP/"translations/de.json", COMP/"translations/en.json"):
            description=json.loads(path.read_text("utf-8"))["config"]["step"]["zeroconf_confirm"]["description"]
            self.assertIn(form["description_placeholders"]["name"], description.format(**form["description_placeholders"]))
        self.assertEqual(flow.unique_id,NETWORK["mac"])
        result=asyncio.run(flow.async_step_zeroconf_confirm({}))
        self.assertEqual(result["type"],"create_entry")
        self.assertEqual(result["data"]["host"],"http://192.0.2.10")
        self.assertEqual(result["data"]["mac"],NETWORK["mac"])

    def test_zeroconf_reject_wrong_device(self):
        flow=self.module.EnergyMeterConfigFlow()
        flow.hass=object()
        async def fetch(session,url):
            return NETWORK if url.endswith("/network") else dict(INFO,api_version=66)
        with patch.object(flow,"_fetch_json",side_effect=fetch):
            result=asyncio.run(flow.async_step_zeroconf(
                self.module.ZeroconfServiceInfo("192.0.2.10",80)))
        self.assertEqual(result["type"],"abort")
        self.assertEqual(result["reason"],"cannot_connect")

    def test_invalid_host(self):
        flow=self.module.EnergyMeterConfigFlow()
        result=asyncio.run(flow.async_step_user({"host":"https://evil.example/"}))
        self.assertEqual(result["errors"]["host"],"invalid_host")
    def test_lifecycle(self):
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
            data={"host":"http://192.0.2.10","mac":NETWORK["mac"]}
        class FakeCoordinator:
            def __init__(self,*args,**kwargs):pass
            async def async_config_entry_first_refresh(self):pass
        async def run():
            h=Hass()
            self.assertTrue(await self.integration.async_setup(h,{}))
            with patch.object(self.integration,"EnergyMeterCoordinator",FakeCoordinator):
                self.assertTrue(await self.integration.async_setup_entry(h,Entry()))
            self.assertIn("test",h.data["energy_meter_ha_fu"])
            self.assertTrue(await self.integration.async_unload_entry(h,Entry()))
            self.assertNotIn("energy_meter_ha_fu",h.data)
        asyncio.run(run())

if __name__=="__main__":
    unittest.main(verbosity=2)
