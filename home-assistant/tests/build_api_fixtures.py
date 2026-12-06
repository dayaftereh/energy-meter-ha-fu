#!/usr/bin/env python3
"""Generate sanitized, deterministic REST API v1 fixtures from live read-only GETs.

Only run with --capture explicitly in a trusted development LAN. Fixture files
have no actual MAC, IP, UID, network configuration, device names, meter totals,
uptime or secrets. Source structure, field keys, type and status are kept.
"""
from pathlib import Path
import argparse
import json
import urllib.request

ROOT=Path(__file__).resolve().parents[2]
DEST=ROOT/"home-assistant"/"tests"/"fixtures"
DEVICES=[
    {"device_id":"m1","slot":1,"slave_id":1,"name":"WS100 Test A","driver_type":"ws100_1943","enabled":True},
    {"device_id":"m2","slot":2,"slave_id":2,"name":"WS100 Test B","driver_type":"ws100_1943","enabled":True},
    {"device_id":"m3","slot":3,"slave_id":3,"name":"DAC1100 Candidate A","driver_type":"dac1100_v2_candidate","enabled":True},
    {"device_id":"m4","slot":4,"slave_id":4,"name":"DAC1100 Candidate B","driver_type":"dac1100_v2_candidate","enabled":True},
]

def write(name, data):
    DEST.mkdir(parents=True,exist_ok=True)
    (DEST/name).write_text(json.dumps(data,indent=2,ensure_ascii=False)+"\n","utf-8")

def capture(base):
    def get(endpoint):
        req=urllib.request.Request(base.rstrip("/")+"/api/v1/"+endpoint,
                                   headers={"Accept":"application/json"})
        with urllib.request.urlopen(req,timeout=8) as response:
            if response.status != 200:raise ValueError("Non-200 "+endpoint)
            return json.load(response)
    info=get("info")
    devices=get("devices")
    config=get("config")
    measurements=get("measurements")
    ota=get("ota")
    if len(devices["devices"])!=4:
        raise ValueError("Captured device count unexpected; refusing to generate misleading fixtures")
    assert [d["driver_type"] for d in devices["devices"]] == [d["driver_type"] for d in DEVICES]
    write("info.json",{
        "api_version":info["api_version"],"firmware":info["firmware"],
        "uptime_ms":120000,"polling":True,"ip":"192.0.2.10"
    })
    write("devices.json",{"api_version":devices["api_version"],"devices":DEVICES})
    write("config.json",{
        "schema_version":config["schema_version"],"revision":1,
        "read_only":config["read_only"],
        "requires_usb_unlock":config["requires_usb_unlock"],
        "max_devices":config["max_devices"],
        "active_count":4,"devices":DEVICES
    })
    sample=[]
    for idx, source in enumerate(measurements["devices"]):
        fields={}
        for name,value in source["fields"].items():
            # A deterministic harmless numeric value, not any meter's real reading.
            # Keep source's field names, actual types and candidate flags.
            synthetic=0.0 if name.startswith("energy_export") else (
                      1.25 if name.startswith("energy_import") else
                      230.5 if name.startswith("voltage") else
                      50.0 if name.startswith("frequency") else
                      0.9 if name.startswith("power_factor") else 2.5)
            fields[name]={"value":synthetic,"status":"ok","age_ms":1000}
            if "verification" in value:fields[name]["verification"]=value["verification"]
        sample.append({"device_id":DEVICES[idx]["device_id"],
                       "slave_id":DEVICES[idx]["slave_id"],"fields":fields})
    write("measurements.json",{
        "api_version":measurements["api_version"],"uptime_ms":120000,
        "polling":True,"devices":sample
    })
    write("ota.json",{"ota_supported":ota["ota_supported"],"mode":ota["mode"],
                      "state":"idle","accepted":0,"rejected":0,
                      "max_image_bytes":ota["max_image_bytes"],
                      "requires_usb_recovery_test":ota["requires_usb_recovery_test"]})
    # Deliberately model stale and unknown statuses; neither represents zero.
    stale=json.loads(json.dumps({"api_version":measurements["api_version"],
               "uptime_ms":120000,"polling":False,"devices":sample}))
    stale_field=stale["devices"][0]["fields"]["active_power_w"]
    stale_field.update(value=None,status="stale",age_ms=180000)
    unknown=stale["devices"][2]["fields"]["voltage_candidate_v"]
    unknown.update(value=None,status="unknown",age_ms=None)
    write("measurements_stale.json",stale)
    empty=json.loads(json.dumps({"schema_version":config["schema_version"],
           "revision":2,"read_only":config["read_only"],
           "requires_usb_unlock":config["requires_usb_unlock"],
           "max_devices":config["max_devices"],"active_count":0,"devices":[]}))
    write("config_empty.json",empty)
    write("measurements_empty.json",{
        "api_version":measurements["api_version"],"uptime_ms":125000,
        "polling":True,"devices":[]})
    print("CAPTURED_AND_SANITIZED", len(sample),"devices",len(list(DEST.glob("*.json"))),"fixtures")

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument("--capture",action="store_true",help="Explicitly capture device read-only endpoints")
    parser.add_argument("--url",default="http://192.168.5.200")
    args=parser.parse_args()
    if not args.capture:parser.error("--capture required (never access hardware implicitly)")
    capture(args.url)

if __name__=="__main__":main()
