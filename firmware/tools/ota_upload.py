#!/usr/bin/env python3
"""Upload a previously SIGNED *.ota (binary + trailing RSA2048 signature) to RP2040 via REST.
Private signing key is not needed on the upload host/Home Assistant.
Update may reboot the device after the response. No internet exposure.
"""
import argparse,json,sys,urllib.request,urllib.error,time
from pathlib import Path
BOARD="energy-meter-ha-fu/rp2040-w5500"
def main(argv=None):
 p=argparse.ArgumentParser(description=__doc__)
 p.add_argument("--url",required=True,help="e.g. http://192.168.5.200")
 p.add_argument("signed_package",type=Path)
 p.add_argument("--status-only",action="store_true")
 p.add_argument("--expect-version",help="Verify this firmware string after OTA reboot")
 p.add_argument("--wait-seconds",type=int,default=45)
 args=p.parse_args(argv)
 base=args.url.rstrip("/")
 try:
  with urllib.request.urlopen(base+"/api/v1/ota",timeout=8) as r:
   info=json.loads(r.read())
  print("OTA_STATE",json.dumps(info,sort_keys=True))
  if not info.get("ota_supported") or info.get("mode")!="signed_rsa2048_pkcs1_sha256":
   raise ValueError("device does not advertise required signed OTA REST capability")
  if args.status_only:
   if args.expect_version:
    with urllib.request.urlopen(base+"/api/v1/info",timeout=8) as r:
     current=json.load(r).get("firmware")
    print("CURRENT_VERSION",current)
    return 0 if current==args.expect_version else 5
   return 0
  payload=args.signed_package.read_bytes()
  if not 16384+256<=len(payload)<=1966080+256:raise ValueError("package length outside allowed range")
  req=urllib.request.Request(base+"/api/v1/ota",data=payload,method="POST",
    headers={"Content-Type":"application/octet-stream","X-OTA-Board":BOARD,
             "Connection":"close"})
  try:
   with urllib.request.urlopen(req,timeout=100) as r:
    result=json.loads(r.read())
    print("UPLOAD_STATUS",r.status,json.dumps(result,sort_keys=True))
    if not (r.status==200 and result.get("ok")):return 3
    if not args.expect_version:
     print("OTA_STAGED_ONLY: no post-boot version proof requested")
     return 0
    deadline=time.monotonic()+max(8,args.wait_seconds)
    last_error="no response"
    while time.monotonic()<deadline:
     time.sleep(2)
     try:
      with urllib.request.urlopen(base+"/api/v1/info",timeout=3) as check:
       info=json.loads(check.read())
      current=info.get("firmware")
      if current==args.expect_version:
       print("OTA_VERIFIED",current,"device_ip",info.get("ip"))
       return 0
      last_error="still running "+str(current)
     except Exception as exc:
      last_error=str(exc)
    print("OTA_NOT_VERIFIED",last_error,file=sys.stderr)
    return 6
  except urllib.error.HTTPError as ex:
   print("UPLOAD_REJECT",ex.code,ex.read().decode("utf-8","replace"))
   return 4
 except Exception as exc:
  print("OTA_UPLOAD_ERROR:",str(exc),file=sys.stderr)
  return 2
if __name__=="__main__":sys.exit(main())
