"""Static contract tests: API fields must have valid HA sensor metadata."""
import json
from pathlib import Path
import unittest

ROOT=Path(__file__).resolve().parents[2]
SCHEMA=json.loads((ROOT/"home-assistant"/"measurement_schema.json").read_text("utf-8"))
UNITS={"voltage":"V","current":"A","power":"W","apparent_power":"VA",
       "reactive_power":"var","frequency":"Hz","power_factor":None,"energy":"kWh"}

class UnitsTest(unittest.TestCase):
    def test_existing_api_fields_are_described(self):
        names=set(SCHEMA["fields"])
        for field in (
          "voltage_v","current_a","active_power_w","apparent_power_va",
          "reactive_power_var","frequency_hz","power_factor",
          "energy_import_kwh","energy_export_kwh","voltage_candidate_v",
          "current_candidate_a","active_power_candidate_w",
          "reactive_power_candidate_var","apparent_power_candidate_va",
          "power_factor_candidate","frequency_candidate_hz",
          "energy_import_candidate_kwh","energy_export_candidate_kwh"):
            self.assertIn(field,names)
    def test_device_class_and_unit(self):
        for name,field in SCHEMA["fields"].items():
            with self.subTest(field=name):
                self.assertEqual(field["unit"],UNITS[field["device_class"]])
                self.assertIn(field["state_class"],("measurement","total_increasing"))
                self.assertEqual(field["state_class"]=="total_increasing",
                                 field["device_class"]=="energy")
    def test_provisional_values_never_in_energy_dashboard(self):
        for name,field in SCHEMA["fields"].items():
            if field["verification"]=="provisional":
                self.assertFalse(field["energy_dashboard_enabled"],name)
    def test_dac_bidirectional_functional_verification_is_persisted(self):
        for key in ("active_power_candidate_w","energy_import_candidate_kwh","energy_export_candidate_kwh"):
            field=SCHEMA["fields"][key]
            self.assertEqual(field["functional_verification"],"functional_verified")
            self.assertEqual(field["functional_scope"],"bidirectional_import_export_direction")
        record=json.loads((ROOT/"firmware"/"validation"/"dac1100-v2-direction-validation.json").read_text("utf-8"))
        self.assertEqual(record["directional_function_qualification"],"fully_qualified")
        self.assertEqual(record["directional_function_verification"],"functional_verified")
        self.assertEqual(record["metrological_qualification"],"not_evaluated")

    def test_energy_import_and_export_separate(self):
        imp=SCHEMA["fields"]["energy_import_kwh"]
        exp=SCHEMA["fields"]["energy_export_kwh"]
        self.assertEqual(imp["unit"],"kWh")
        self.assertEqual(exp["unit"],"kWh")
        self.assertTrue(imp["energy_dashboard_enabled"])
        self.assertTrue(exp["energy_dashboard_enabled"])
if __name__=="__main__":
    unittest.main(verbosity=2)
