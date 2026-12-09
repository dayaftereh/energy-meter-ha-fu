"""Read-only gateway OTA preflight contract tests (no hardware writes)."""
from __future__ import annotations

import importlib.util
import pathlib
import unittest
from unittest.mock import patch

ROOT=pathlib.Path(__file__).resolve().parents[2]
SPEC=importlib.util.spec_from_file_location("ota_preflight",ROOT/"firmware"/"tools"/"ota_preflight.py")
MODULE=importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MODULE)


class OTAPreflightTests(unittest.TestCase):
    def fixtures(self):
        return {
            "/api/v1/info":{"api_version":1,"firmware":"EM-HA-FU-1.3.11-ota","ip":"192.168.178.203"},
            "/api/v1/ota":{"ota_supported":True,"mode":"signed_rsa2048_pkcs1_sha256","state":"idle"},
            "/api/v1/devices":{"api_version":1,"devices":[{"device_id":"m1","enabled":True}]},
            "/api/v1/measurements":{"api_version":1,"devices":[{"device_id":"m1","fields":{}}]},
        }

    def test_successful_read_only_preflight(self):
        endpoints=self.fixtures()
        with patch.object(MODULE,"fetch_json",side_effect=lambda base,path:endpoints[path]) as fetch:
            result=MODULE.run("http://192.168.178.203")
        self.assertEqual(fetch.call_count,4)
        self.assertEqual(result["result"],"OTA_READ_ONLY_PREFLIGHT_PASS")
        self.assertEqual(result["enabled_devices"],1)

    def test_ota_not_supported_rejected(self):
        endpoints=self.fixtures()
        endpoints["/api/v1/ota"]["ota_supported"]=False
        with patch.object(MODULE,"fetch_json",side_effect=lambda base,path:endpoints[path]):
            with self.assertRaises(MODULE.PreflightError):
                MODULE.run("http://192.168.178.203")

    def test_unsigned_ota_rejected(self):
        endpoints=self.fixtures()
        endpoints["/api/v1/ota"]["mode"]="unsigned"
        with patch.object(MODULE,"fetch_json",side_effect=lambda base,path:endpoints[path]):
            with self.assertRaises(MODULE.PreflightError):
                MODULE.run("http://192.168.178.203")

    def test_unmatched_meter_rejected(self):
        endpoints=self.fixtures()
        endpoints["/api/v1/measurements"]["devices"]=[]
        with patch.object(MODULE,"fetch_json",side_effect=lambda base,path:endpoints[path]):
            with self.assertRaises(MODULE.PreflightError):
                MODULE.run("http://192.168.178.203")

    def test_reject_unsafe_url_forms(self):
        for url in ("https://example.com","http://user:pass@192.168.1.1","http://192.168.1.1/?upload=1"):
            with self.subTest(url=url):
                with self.assertRaises(MODULE.PreflightError):
                    MODULE.run(url)

    def test_only_get_method_in_http_client(self):
        text=(ROOT/"firmware"/"tools"/"ota_preflight.py").read_text(encoding="utf-8")
        self.assertIn('method="GET"',text)
        self.assertNotIn("urlopen(request, data=",text)


if __name__=="__main__":
    unittest.main()
