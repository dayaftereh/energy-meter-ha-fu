"""Brand assets are embedded in RP2040 UI and packed with HA custom integration."""
from pathlib import Path
import base64
import re
import struct
import unittest
import xml.etree.ElementTree as ET

ROOT=Path(__file__).resolve().parents[2]
SRC=(ROOT/"firmware/src/main.cpp").read_text("utf-8")
BRAND=ROOT/"custom_components/energy_meter_ha_fu/brand"
ASSETS=ROOT/"assets/branding"

class BrandingTests(unittest.TestCase):
    def test_svg_originals_are_valid(self):
        for name in ("energy-meter-icon.svg","energy-meter-logo.svg","energy-meter-bridge.svg"):
            svg=ET.parse(ASSETS/name).getroot()
            self.assertTrue(svg.tag.endswith("svg"))
            self.assertIn("viewBox",svg.attrib)
            self.assertLess((ASSETS/name).stat().st_size,8000)

    def test_web_favicon_and_header_same_master(self):
        lines=re.findall(r'data:image/svg\+xml;base64,([A-Za-z0-9+/=]+)', SRC)
        self.assertEqual(len(lines),2)
        source=(ASSETS/"energy-meter-icon.svg").read_bytes()
        for encoded in lines:
            self.assertEqual(base64.b64decode(encoded),source)
        self.assertIn('rel="icon"',SRC)
        self.assertIn('class="brand-icon"',SRC)
        self.assertIn("EM-HA-FU-1.3.10-ota",SRC)

    def test_ha_2026_3_native_brand_pngs(self):
        for name,expected in (("icon.png",(256,256)),("icon@2x.png",(512,512)),("logo.png",(570,128))):
            data=(BRAND/name).read_bytes()
            self.assertEqual(data[:8],b"\x89PNG\r\n\x1a\n")
            self.assertEqual(struct.unpack_from(">II",data,16),expected)
            self.assertLess(len(data),120000)
        self.assertEqual((BRAND/"icon.png").read_bytes(),(ASSETS/"energy-meter-icon-256.png").read_bytes())
        self.assertEqual((BRAND/"logo.png").read_bytes(),(ASSETS/"energy-meter-logo-preview.png").read_bytes())

    def test_no_remote_brand_dependency(self):
        self.assertNotIn("brands.home-assistant.io", SRC)
        self.assertNotIn("https://", SRC.split('<link rel="icon"',1)[1].split('>',1)[0])

if __name__=="__main__":
    unittest.main()
