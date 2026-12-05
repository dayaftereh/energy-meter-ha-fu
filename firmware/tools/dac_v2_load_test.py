#!/usr/bin/env python3
"""Read-only measurement capture for DAC1100 V2 load validation.
Run while a known, safely connected load is switched by a qualified person.
No Modbus writes or mains switching. Candidate register values are NOT certified.
"""
import argparse
import csv
import datetime as dt
import json
import math
import time
import urllib.request
from pathlib import Path

FIELDS = [
    "voltage_candidate_v", "current_candidate_a", "active_power_candidate_w",
    "reactive_power_candidate_var", "apparent_power_candidate_va",
    "power_factor_candidate", "frequency_candidate_hz",
    "energy_import_candidate_kwh", "energy_export_candidate_kwh",
]

def get_snapshot(base):
    with urllib.request.urlopen(base.rstrip("/") + "/api/v1/measurements", timeout=5) as r:
        result = json.load(r)
    if not result.get("polling"):
        raise RuntimeError("Modbus polling is not active")
    return result

def main():
    parser = argparse.ArgumentParser(description="DAC1100 V2 FC04 candidate load comparison")
    parser.add_argument("--url", default="http://192.168.5.200")
    parser.add_argument("--duration", type=int, default=180, help="seconds, default 180")
    parser.add_argument("--interval", type=float, default=10, help="sample cadence, default 10 s")
    parser.add_argument("--ids", type=int, nargs="+", default=[3, 4], help="Modbus slave ids")
    args = parser.parse_args()
    if args.duration < 1 or args.duration > 86400 or args.interval < 1:
        parser.error("duration must be 1..86400 and interval at least 1 s")
    output = Path(__file__).parent / "output"
    output.mkdir(exist_ok=True)
    name = "dac1100_v2_load_" + dt.datetime.now().strftime("%Y%m%d_%H%M%S") + ".csv"
    path = output / name
    columns = ["timestamp_local", "uptime_ms", "slave_id", "state"] + FIELDS
    first = {}
    last = {}
    samples = 0
    start = time.monotonic()
    next_at = start
    try:
        with path.open("w", newline="", encoding="utf-8-sig") as file:
            writer = csv.DictWriter(file, fieldnames=columns)
            writer.writeheader()
            while True:
                now = time.monotonic()
                if now < next_at:
                    time.sleep(next_at - now)
                snapshot = get_snapshot(args.url)
                timestamp = dt.datetime.now().isoformat(timespec="seconds")
                for dev in snapshot.get("devices", []):
                    if dev.get("slave_id") not in args.ids:
                        continue
                    fields = dev.get("fields", {})
                    row = {"timestamp_local": timestamp, "uptime_ms": snapshot.get("uptime_ms"),
                           "slave_id": dev["slave_id"], "state": "ok"}
                    for key in FIELDS:
                        value = fields.get(key, {})
                        if value.get("status") != "ok":
                            row["state"] = "incomplete"
                        row[key] = value.get("value", "") if value.get("status") == "ok" else ""
                    writer.writerow(row)
                    sid = dev["slave_id"]
                    first.setdefault(sid, row)
                    last[sid] = row
                    print(sid, timestamp, "U=", row["voltage_candidate_v"],
                          "I=", row["current_candidate_a"], "P=", row["active_power_candidate_w"],
                          "E+=", row["energy_import_candidate_kwh"], row["state"], flush=True)
                    samples += 1
                file.flush()
                next_at += args.interval
                if time.monotonic() - start >= args.duration:
                    break
    except Exception as exc:
        print("Acquisition interrupted:", exc)
    print("CSV:", path)
    print("Rows:", samples)
    for sid, v in last.items():
        initial = first[sid]
        print("Slave", sid)
        for key in ("energy_import_candidate_kwh", "energy_export_candidate_kwh"):
            if initial.get(key, "") != "" and v.get(key, "") != "":
                difference = float(v[key]) - float(initial[key])
                print("  delta", key, "=", round(difference, 6), "(unverified kWh unit)")
        print("  final current", v["current_candidate_a"], "final power", v["active_power_candidate_w"])
    print("Compare current, power and energy delta with physical meter display and known load.")
    print("No changes to meter registers or mains switching performed.")

if __name__ == "__main__":
    main()
