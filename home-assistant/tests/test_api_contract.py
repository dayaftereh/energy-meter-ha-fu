#!/usr/bin/env python3
"""Offline API-v1 contract tests based on sanitized live hardware GET captures."""
from pathlib import Path
import json
import re
import unittest

ROOT=Path(__file__).resolve().parents[2]
FIX=ROOT/"home-assistant"/"tests"/"fixtures"
METADATA=json.loads((ROOT/"home-assistant"/"measurement_schema.json").read_text("utf-8"))["fields"]
API_DOCS=(ROOT/"docs"/"api-v1.md").read_text("utf-8")
FIRMWARE_FIELDS=(ROOT/"firmware"/"src"/"meter_profiles.h").read_text("utf-8")
REQUIRED=("info","devices","config","config_empty","measurements",
          "measurements_stale","measurements_empty","ota")

def load(name):
    return json.loads((FIX/(name+".json")).read_text("utf-8"))

def validate_devices(items):
    assert isinstance(items,list) and len(items)<=32
    slots=set()
    slaves=set()
    for item in items:
        assert set(("device_id","slot","slave_id","name","driver_type","enabled")) <= item.keys()
        assert isinstance(item["slot"],int) and 1<=item["slot"]<=32
        assert item["device_id"]=="m"+str(item["slot"])
        assert isinstance(item["slave_id"],int) and 1<=item["slave_id"]<=247
        assert item["driver_type"] in ("ws100_1943","dac1100_v2_candidate")
        assert isinstance(item["enabled"],bool)
        assert isinstance(item["name"],str)
        assert item["slot"] not in slots
        assert item["slave_id"] not in slaves
        slots.add(item["slot"])
        slaves.add(item["slave_id"])

def validate_reading(reading, candidate=False):
    assert set(("value","status","age_ms"))<=reading.keys()
    assert reading["status"] in ("ok","stale","unknown")
    if reading["status"]=="ok":
        assert isinstance(reading["value"],(int,float)) and not isinstance(reading["value"],bool)
        assert isinstance(reading["age_ms"],int) and reading["age_ms"]>=0
    else:
        assert reading["value"] is None or isinstance(reading["value"],(int,float))
        assert reading["age_ms"] is None or (
            isinstance(reading["age_ms"],int) and reading["age_ms"]>=0)
    if candidate:
        assert reading.get("verification")=="provisional"
    else:
        assert "verification" not in reading

class ApiContract(unittest.TestCase):
    def test_all_fixtures_exist_and_are_serializable(self):
        for name in REQUIRED:
            with self.subTest(fixture=name):
                obj=load(name)
                self.assertIsInstance(obj,dict)
                self.assertEqual(json.loads(json.dumps(obj)),obj)

    def test_firmware_info_and_api_version(self):
        obj=load("info")
        self.assertEqual(obj["api_version"],1)
        self.assertTrue(obj["firmware"].startswith("EM-HA-FU-"))
        self.assertIsInstance(obj["uptime_ms"],int)
        self.assertIsInstance(obj["polling"],bool)
        self.assertIsInstance(obj["ip"],str)

    def test_device_contract_and_config_revision(self):
        devices=load("devices")
        config=load("config")
        self.assertEqual(devices["api_version"],1)
        validate_devices(devices["devices"])
        validate_devices(config["devices"])
        self.assertEqual(devices["devices"],config["devices"])
        self.assertEqual(config["schema_version"],3)
        self.assertEqual(config["max_devices"],32)
        self.assertEqual(config["active_count"],len(config["devices"]))
        self.assertIsInstance(config["revision"],int)
        self.assertFalse(config["read_only"])
        self.assertFalse(config["requires_usb_unlock"])

    def test_real_captured_profile_split(self):
        items=load("devices")["devices"]
        self.assertEqual(sum(d["driver_type"]=="ws100_1943" for d in items),2)
        self.assertEqual(sum(d["driver_type"]=="dac1100_v2_candidate" for d in items),2)

    def test_every_measurement_field_has_unit_metadata(self):
        mapping={d["device_id"]:d for d in load("devices")["devices"]}
        obj=load("measurements")
        self.assertEqual(obj["api_version"],1)
        self.assertIsInstance(obj["uptime_ms"],int)
        self.assertIsInstance(obj["polling"],bool)
        for device in obj["devices"]:
            with self.subTest(device=device["device_id"]):
                ref=mapping[device["device_id"]]
                self.assertEqual(device["slave_id"],ref["slave_id"])
                self.assertIsInstance(device["fields"],dict)
                for name,reading in device["fields"].items():
                    self.assertIn(name,METADATA)
                    is_candidate=ref["driver_type"]=="dac1100_v2_candidate"
                    self.assertEqual("candidate" in name,is_candidate)
                    validate_reading(reading,candidate=is_candidate)
                    self.assertEqual(
                        METADATA[name]["verification"]=="provisional",is_candidate)

    def test_offline_and_unknown_never_get_zero_filled(self):
        obj=load("measurements_stale")
        stale=obj["devices"][0]["fields"]["active_power_w"]
        missing=obj["devices"][2]["fields"]["voltage_candidate_v"]
        self.assertEqual((stale["status"],stale["value"]),("stale",None))
        self.assertEqual((missing["status"],missing["value"]),("unknown",None))
        self.assertEqual(missing["verification"],"provisional")
        self.assertFalse(obj["polling"])

    def test_zero_devices_well_formed(self):
        cfg=load("config_empty")
        measured=load("measurements_empty")
        validate_devices(cfg["devices"])
        self.assertEqual(cfg["active_count"],0)
        self.assertEqual(measured["devices"],[])

    def test_signed_ota_capability(self):
        obj=load("ota")
        self.assertTrue(obj["ota_supported"])
        self.assertEqual(obj["mode"],"signed_rsa2048_pkcs1_sha256")
        self.assertEqual(obj["state"],"idle")
        self.assertEqual(obj["max_image_bytes"],1966080)
        self.assertTrue(obj["requires_usb_recovery_test"])

    def test_docs_fields_covered(self):
        match=re.search(r"WS100-1943: (.+?)\.",API_DOCS)
        self.assertIsNotNone(match)
        ws=[x.strip().strip(chr(96)) for x in match.group(1).split(",")]
        self.assertEqual(len(ws),9)
        dac_match=re.search(r"DAC1100 V2 \(candidate mapping\): (.+?)\.",API_DOCS)
        self.assertIsNotNone(dac_match)
        dac=[x.strip().strip(chr(96)) for x in dac_match.group(1).split(",")]
        self.assertEqual(len(dac),9)
        self.assertEqual(set(ws+dac),set(METADATA))
        ws_from_fw=re.findall(r'\{"([a-z_]+)",0x[0-9a-f]+,',FIRMWARE_FIELDS)
        self.assertEqual(set(ws),set(ws_from_fw))

    def test_invalid_device_duplicate_slot_rejected(self):
        items=load("devices")["devices"]
        with self.assertRaises(AssertionError):
            validate_devices(items+[items[0]])

    def test_invalid_unknown_driver_rejected(self):
        bad=json.loads(json.dumps(load("devices")["devices"]))
        bad[0]["driver_type"]="invented"
        with self.assertRaises(AssertionError):
            validate_devices(bad)

    def test_status_not_interpreted_as_meter_reset(self):
        obj=load("measurements_stale")
        for device in obj["devices"]:
            for name,reading in device["fields"].items():
                if reading["status"]!="ok":
                    self.assertIsNone(reading["value"])

if __name__=="__main__":
    unittest.main(verbosity=2)
