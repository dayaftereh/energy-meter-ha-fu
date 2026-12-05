#!/usr/bin/env python3
"""Non-destructive negative OTA REST tests against RP2040 OTA lab firmware.
Run only while USB recovery is physically available. No valid OTA is committed.
"""
import argparse,http.client,json,time,urllib.request
from pathlib import Path
from urllib.parse import urlparse
BOARD="energy-meter-ha-fu/rp2040-w5500"
def main():
 ap=argparse.ArgumentParser()
 ap.add_argument("--url",required=True)
 ap.add_argument("--signed-package",required=True,type=Path)
 a=ap.parse_args()
 u=urlparse(a.url)
 assert u.scheme=="http" and u.hostname
 def get(route):
  with urllib.request.urlopen(a.url.rstrip("/")+route,timeout=8) as r:
   return json.loads(r.read())
 def post(data,board=BOARD,length=None):
  conn=http.client.HTTPConnection(u.hostname,u.port or 80,timeout=15)
  conn.putrequest("POST","/api/v1/ota")
  conn.putheader("Content-Type","application/octet-stream")
  conn.putheader("X-OTA-Board",board)
  conn.putheader("Content-Length",str(length if length is not None else len(data)))
  conn.endheaders()
  if data:conn.send(data)
  response=conn.getresponse()
  body=response.read().decode("utf-8","replace")
  conn.close()
  return response.status,body
 initial=get("/api/v1/info")["firmware"]
 config=get("/api/v1/config")
 print("INITIAL",initial,"REV",config["revision"],"DEVICES",config["active_count"])
 data=a.signed_package.read_bytes()
 assert len(data)>16*1024+256
 tests=[]
 def test(name,call,expect=400):
  status,body=call()
  good=status==expect
  print(("PASS" if good else "FAIL"),name,"HTTP",status,body.strip()[:140])
  tests.append(good)
 test("wrong_board",lambda:post(data[:1024],"wrong/board",len(data)))
 test("oversized_length",lambda:post(b"",BOARD,1966080+257))
 broken=bytearray(data)
 broken[-1]^=1
 test("bad_rsa_signature",lambda:post(broken))
 # A deliberately truncated connection must be rejected and never reboot.
 c=http.client.HTTPConnection(u.hostname,u.port or 80,timeout=8)
 c.putrequest("POST","/api/v1/ota")
 c.putheader("Content-Type","application/octet-stream")
 c.putheader("X-OTA-Board",BOARD)
 c.putheader("Content-Length",str(len(data)))
 c.endheaders()
 c.send(data[:4096])
 c.close()
 time.sleep(6)
 current=get("/api/v1/info")["firmware"]
 cfg=get("/api/v1/config")
 ota=get("/api/v1/ota")
 unchanged=(current==initial and cfg["revision"]==config["revision"] and
            cfg["active_count"]==config["active_count"])
 print(("PASS" if unchanged else "FAIL"),"truncated_socket_abort","firmware",current,
       "config_revision",cfg["revision"],"ota_state",ota["state"])
 tests.append(unchanged)
 print(f"OTA_REST_NEGATIVE_TESTS {sum(tests)}/{len(tests)} PASS")
 if not all(tests):raise SystemExit(2)
if __name__=="__main__":main()
