"""Regression gates for DAC1100 V2 direction-validated firmware source.

Checks static field ordering because the bit/word map and HA API keys
must remain ABI-compatible with the deployed 1.3.4 firmware.
"""
from pathlib import Path
import json
import re
import unittest

ROOT=Path(__file__).resolve().parents[2]
SRC=(ROOT/"firmware/src/main.cpp").read_text("utf-8")
VALIDATION=json.loads((ROOT/"firmware/validation/dac1100-v2-direction-validation.json").read_text("utf-8"))

class DacDirection(unittest.TestCase):
    def test_firmware_version(self):
        self.assertIn('EM-HA-FU-1.3.7-ota', SRC)

    def test_field_order_and_register_map_stable(self):
        block=SRC.split('static constexpr meters::Field dac_candidates[9]={',1)[1].split('};',1)[0]
        fields=re.findall(r'\{"([^"]+)",(0x[0-9A-Fa-f]+),2,1.0,meters::Kind::FLOAT32\}',block)
        self.assertEqual(fields,[
            ("voltage_candidate_v","0x0000"),
            ("current_candidate_a","0x0006"),
            ("active_power_candidate_w","0x000C"),
            ("reactive_power_candidate_var","0x0012"),
            ("apparent_power_candidate_va","0x0018"),
            ("power_factor_candidate","0x001E"),
            ("frequency_candidate_hz","0x0030"),
            ("energy_import_candidate_kwh","0x0500"),
            ("energy_export_candidate_kwh","0x0502"),
        ])

    def test_only_power_direction_and_two_energy_fields_promoted(self):
        self.assertIn("direction_verified=(i==2 || i==7 || i==8)",SRC)
        self.assertIn("direction_verified", SRC)
        self.assertIn("direction_verified", SRC)

    def test_current_still_unsigned_and_profile_not_metrologically_certified(self):
        self.assertEqual(VALIDATION["overall_profile_status"],"direction_functionally_verified")
        self.assertTrue(VALIDATION["import_direction"]["status"].startswith("observed"))
        self.assertTrue(VALIDATION["export_direction"]["status"].startswith("observed"))
        self.assertFalse(VALIDATION["firmware_release_gate"]["production_map_verified"])
        self.assertFalse(VALIDATION["home_assistant_gates"]["candidate_energy_total_increasing_enabled"])

    def test_i18n_labels_are_field_specific(self):
        labels = SRC.split("const labelMap=", 1)[1].split("};", 1)[0]
        self.assertNotIn("ungeprüft", labels.lower())
        self.assertNotIn("unverified", labels.lower())
        self.assertIn("Strombetrag (ohne Richtung)", labels)
        self.assertIn("Current magnitude (unsigned)", labels)
        self.assertIn("Wirkleistung (Richtung geprüft)", labels)
        self.assertIn("Active power (direction verified)", labels)
        self.assertIn("Energiebezug (Richtung geprüft)", labels)
        self.assertIn("Energieeinspeisung (Richtung geprüft)", labels)
        self.assertIn("Blindleistung (vorläufig)", labels)
        self.assertIn("Scheinleistung (vorläufig)", labels)

    def test_ui_warning_is_truthful(self):
        self.assertIn("Richtung geprüft; übrige Werte vorläufig",SRC)
        self.assertNotIn("const provisional=Object.keys(d.fields).some(k=>k.includes('candidate'));",SRC)

if __name__=="__main__":
    unittest.main()
