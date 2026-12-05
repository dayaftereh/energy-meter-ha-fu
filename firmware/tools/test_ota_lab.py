#!/usr/bin/env python3
"""Offline negative OTA preflight tests, independent of hardware and HTTP."""
from pathlib import Path
import tempfile
import hashlib
from ota_lab_check import validate_file, BOARD_FAMILY, OTA_STAGE_MAX_BYTES, CONFIG_BANK_0

def test_case(name, fn, expected, results):
    try:
        fn()
    except ValueError as exc:
        ok = not expected and bool(str(exc))
        message = str(exc)
    else:
        ok = expected
        message = "PASS" if ok else "accepted unexpected bad image"
    results.append((name, ok, message))
    print(("PASS" if ok else "FAIL") + " " + name + " " + message)

def main():
    results=[]
    with tempfile.TemporaryDirectory() as td:
        folder=Path(td)
        binary=folder/"sample.bin"
        binary.write_bytes(b"RP2040 OTA PREFLIGHT LAB IMAGE" * 800)
        base={"board":BOARD_FAMILY, "format":"arduino-pico-bin", "version":"1.3.0-lab",
              "sha256":hashlib.sha256(binary.read_bytes()).hexdigest()}
        test_case("accept_valid_manifest",lambda:validate_file(binary,base),True,results)
        test_case("reject_board_mismatch",lambda:validate_file(binary,{**base,"board":"other"}),False,results)
        test_case("reject_wrong_format",lambda:validate_file(binary,{**base,"format":"uf2"}),False,results)
        test_case("reject_bad_digest",lambda:validate_file(binary,{**base,"sha256":"0"*64}),False,results)
        test_case("reject_missing_version",lambda:validate_file(binary,{**base,"version":""}),False,results)
        uf2=folder/"sample.uf2";uf2.write_bytes(binary.read_bytes())
        test_case("reject_uf2_upload",lambda:validate_file(uf2,base),False,results)
        binary.write_bytes(b"too short")
        test_case("reject_truncated_binary",lambda:validate_file(binary,base),False,results)
        assert CONFIG_BANK_0 == 0xFFE000
        # Stage must leave 128 KiB filesystem reserve and always exclude the 8KiB configs.
        assert OTA_STAGE_MAX_BYTES == 0x1E0000
    count=sum(ok for _,ok,_ in results)
    print(f"OTA_LAB_PREFLIGHT {count}/{len(results)} PASS")
    if count!=len(results):raise SystemExit(1)

if __name__=="__main__":main()
