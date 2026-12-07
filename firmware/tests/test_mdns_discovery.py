"""Regression contract checks for W5500 DNS-SD advertiser / HA discovery."""
from pathlib import Path
import importlib.util
import struct
import unittest

ROOT=Path(__file__).resolve().parents[2]
HEADER=(ROOT/"firmware/src/mdns_advertiser.h").read_text("utf-8")
MAIN=(ROOT/"firmware/src/main.cpp").read_text("utf-8")
MANIFEST=(ROOT/"custom_components/energy_meter_ha_fu/manifest.json").read_text("utf-8")
PROBE=ROOT/"firmware/tools/mdns_probe.py"

spec=importlib.util.spec_from_file_location("mdns_probe",PROBE)
mod=importlib.util.module_from_spec(spec)
spec.loader.exec_module(mod)

class MdnsDiscoveryContract(unittest.TestCase):
    def test_exact_ha_service(self):
        self.assertIn('"_energy-meter._tcp.local."',MANIFEST)
        self.assertIn('"_energy-meter._tcp.local"',HEADER)
        self.assertIn('EthernetUDP',HEADER)
        self.assertIn('beginMulticast(IPAddress(224,0,0,251),PORT)',HEADER)
        self.assertIn('mdns.tick(Ethernet.localIP())',MAIN)
        self.assertIn('mdns.begin(mac_text,Ethernet.localIP())',MAIN)

    def test_no_ip_based_identity(self):
        self.assertIn('energy-meter-%s.local',HEADER)
        self.assertIn('mac=%s',HEADER)
        self.assertIn('p.word(80)',HEADER)
        self.assertIn('p.byte(ip_[i])',HEADER)

    def test_bounded_packet_not_unrelated_query(self):
        self.assertIn('uint8_t b[512]',HEADER)
        self.assertIn('size<=int(sizeof(q))',HEADER)
        self.assertIn('eq_name(query,service_)',HEADER)
        self.assertIn('eq_name(query,browse_)',HEADER)

    def test_wire_reply_parser(self):
        # Build a synthetic RFC6763 DNS-SD answer with correct encoded PTR,
        # SRV, TXT, A. Ensure the network test will reject malformed packets.
        owner=mod.namewire("_energy-meter._tcp.local")
        inst=mod.namewire("Energy Meter demo._energy-meter._tcp.local")
        host=mod.namewire("energy-meter-demo.local")
        rr=lambda name,typ,cls,body: name+struct.pack("!HHIH",typ,cls,120,len(body))+body
        txt=b"\x05api=1"+b"\x07path=/"
        data=struct.pack("!HHHHHH",0,0x8400,0,4,0,0)
        data+=rr(owner,12,1,inst)
        data+=rr(inst,33,0x8001,struct.pack("!HHH",0,0,80)+host)
        data+=rr(inst,16,0x8001,txt)
        data+=rr(host,1,0x8001,bytes([192,168,5,200]))
        rows=mod.parse(data)
        self.assertEqual(len(rows),4)
        self.assertEqual(rows[1]["value"],"energy-meter-demo.local:80")
        self.assertEqual(rows[3]["value"],"192.168.5.200")
        self.assertTrue(rows[1]["unique"])
        self.assertEqual(rows[0]["ttl"],120)
        with self.assertRaises(ValueError):
            mod.parse(data[:-2])

if __name__=="__main__":
    unittest.main()
