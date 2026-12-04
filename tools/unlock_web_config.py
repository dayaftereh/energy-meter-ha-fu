#!/usr/bin/env python3
"""Issue a one-use, 120s web-configuration code via physical RP2040 USB.
Device must be connected to the LLO Desktop Agent. Never print codes in
persistent logs or paste them into an untrusted site.
"""
import re,time
import serial
from serial.tools import list_ports
uid="E462644007344333"
ports=[p for p in list_ports.comports() if p.serial_number==uid]
if len(ports)!=1:
    raise SystemExit("RP2040 mit der erwarteten UID nicht eindeutig angeschlossen")
with serial.Serial(ports[0].device,115200,timeout=.25) as s:
    s.reset_input_buffer()
    s.write(b"cfg web unlock\n")
    s.flush()
    time.sleep(.65)
    response=s.read(2600).decode("utf-8",errors="replace")
match=re.search(r"WEB_CONFIG_CODE ([A-Fa-f0-9]{16})",response)
if not match:
    raise SystemExit("Kein Freigabecode empfangen (COM-Port belegt oder falsche Firmware?)")
print("USB-Freigabecode:",match.group(1))
print("Gilt 120 Sekunden und nur fuer eine Speicherung.")
print("Weboberflaeche: http://192.168.5.200/")
