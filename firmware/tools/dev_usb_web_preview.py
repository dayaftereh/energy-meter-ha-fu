#!/usr/bin/env python3
"""Development-only live dashboard preview on LLO Desktop Agent.
Real measurements from RP2040 USB serial; W5500 DHCP is NOT used.
Hosts the exact embedded HTML extracted from src/main.cpp, with a visible badge.
No device configuration writes; loopback host only.
"""
import json,re,serial,time,threading,html
from pathlib import Path
from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
from serial.tools import list_ports
ROOT=Path(__file__).resolve().parents[1]
src=(ROOT/"src"/"main.cpp").read_text(encoding="utf-8")
page=src.split('static const char webpage[] PROGMEM=R"html(',1)[1].split(')html";',1)[0]
page=page.replace('Gateway aktiv - Uptime','USB-Vorschau aktiv - Laufzeit').replace('<body>','<body><aside style="padding:10px;background:#643c12;color:white;border:2px solid #ffbd77">Entwicklungs-Vorschau ueber USB auf LLO Desktop – <b>nicht</b> der W5500-Webserver. Die Messdaten kommen live vom RP2040; Ethernet/DHCP ist noch nicht funktionsfaehig.</aside>')
state={"api_version":1,"uptime_ms":0,"polling":True,"devices":[]}
devices=[{"device_id":f"m00{i}","slave_id":i,"name":n,"driver_type":t,"enabled":True} for i,n,t in [(1,"WS100-1","ws100_1943"),(2,"WS100-2","ws100_1943"),(3,"DAC-3","dac1100_v2_candidate"),(4,"DAC-4","dac1100_v2_candidate")]]
for d in devices:
    state["devices"].append({"device_id":d["device_id"],"slave_id":d["slave_id"],"fields":{}})
lock=threading.Lock()
t0=time.monotonic()
def collect():
    port=[p for p in list_ports.comports() if p.serial_number=="E462644007344333"]
    if len(port)!=1: raise RuntimeError(f"RP2040 UID port missing: {port}")
    with serial.Serial(port[0].device,115200,timeout=.25) as s:
        s.write(b"poll on\n")
        print("USB connected",port[0].device,flush=True)
        while True:
            # 10 second snapshot cadence, no extra Modbus calls.
            s.reset_input_buffer()
            s.write(b"measurements\n")
            deadline=time.monotonic()+2.5
            values={}
            header=None
            while time.monotonic()<deadline:
                line=s.readline().decode(errors="replace").strip()
                if line.startswith("POLL enabled="): header=line
                if line.startswith("VALUE id="):
                    kv=dict(re.findall(r"(\w+)=([^\s]+)",line))
                    try:
                        idx=int(kv["id"])-1
                        if idx not in range(4): continue
                        value=None if kv["value"]=="null" else float(kv["value"])
                        age=None if kv["age_ms"]=="-1" else int(kv["age_ms"])
                        values.setdefault(idx,{})[kv["field"]]={"value":value,"status":kv["state"],"age_ms":age}
                    except (KeyError,ValueError):pass
                if "VALUE id=4 field=frequency_candidate_hz" in line:break
            with lock:
                state["uptime_ms"]=int((time.monotonic()-t0)*1000)
                if header:state["polling"]="enabled=1" in header
                for idx,fields in values.items():state["devices"][idx]["fields"]=fields
            print("SNAPSHOT",len(values),"devices", "fields",sum(map(len,values.values())),flush=True)
            time.sleep(7.5)
threading.Thread(target=collect,daemon=True).start()
class Handler(BaseHTTPRequestHandler):
    def do_GET(self):
        path=self.path.split("?",1)[0]
        if path in ("/","/index.html"):
            data=page.encode("utf-8");ct="text/html; charset=utf-8"
        elif path=="/api/v1/info":
            data=json.dumps({"api_version":1,"firmware":"EM-HA-FU-0.6.4 (USB preview)","uptime_ms":state["uptime_ms"],"polling":state["polling"]}).encode();ct="application/json"
        elif path=="/api/v1/devices":
            data=json.dumps({"api_version":1,"devices":devices}).encode();ct="application/json"
        elif path=="/api/v1/measurements":
            with lock:data=json.dumps(state).encode()
            ct="application/json"
        elif path=="/api/v1/config":
            data=json.dumps({"schema_version":1,"revision":3,"read_only":True,"max_devices":4,"devices":devices}).encode();ct="application/json"
        else:
            self.send_error(404);return
        self.send_response(200);self.send_header("Content-Type",ct)
        self.send_header("Content-Length",str(len(data)));self.send_header("Cache-Control","no-store")
        self.end_headers();self.wfile.write(data)
    def log_message(self,fmt,*args):print("HTTP",fmt%args,flush=True)
httpd=ThreadingHTTPServer(("127.0.0.1",8765),Handler)
print("PREVIEW http://127.0.0.1:8765",flush=True)
httpd.serve_forever()
