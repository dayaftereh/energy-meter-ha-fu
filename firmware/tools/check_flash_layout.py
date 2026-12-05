"""PlatformIO post-build guard: protect the last two 4KiB RP2040 flash config banks."""
from pathlib import Path
import subprocess

Import("env")

FLASH_BYTES = 16 * 1024 * 1024
XIP_BASE = 0x10000000
BANK_START = FLASH_BYTES - 2*4096           # 0xFFE000
EEPROM_SYMBOL = XIP_BASE + FLASH_BYTES - 4096
LAB_EEPROM_SYMBOL = XIP_BASE + FLASH_BYTES - 3*4096  # 0x10FFD000
LAB_FS_START = LAB_EEPROM_SYMBOL - 2*1024*1024
BANK_START_XIP = XIP_BASE + BANK_START

def verify_layout(source, target, env):
    elf = Path(env.subst("$BUILD_DIR")) / (env.subst("$PROGNAME") + ".elf")
    bin_file = Path(str(target[0]))
    nm = str(Path(env.PioPlatform().get_package_dir("toolchain-rp2040-earlephilhower")) / "bin" / "arm-none-eabi-nm.exe")
    output = subprocess.check_output([nm, str(elf)], text=True, errors="replace")
    symbol_rows = [row.split() for row in output.splitlines() if row.split()]
    def sym(symbol):
        matches = [int(row[0], 16) for row in symbol_rows if row[-1] == symbol]
        return matches[0] if len(matches) == 1 else None
    ota_lab = env["PIOENV"] == "ota_lab"
    expected_eeprom = LAB_EEPROM_SYMBOL if ota_lab else EEPROM_SYMBOL
    if sym("_EEPROM_start") != expected_eeprom:
        raise RuntimeError(
            "Unsafe RP2040 config layout: _EEPROM_start=%r, expected 0x%08X. "
            "Never change flash dimensions without updating the memory map guard."
            % (sym("_EEPROM_start"), expected_eeprom)
        )
    fs_start, fs_end = sym("_FS_start"), sym("_FS_end")
    # Reject any filesystem, from any environment, overlapping our immutable
    # physical A/B banks. The native Arduino-Pico FS default is unsafe here.
    if fs_start is not None and fs_end is not None:
        if fs_start >= fs_end:
            raise RuntimeError("Bad LittleFS start/end range")
        if fs_start < XIP_BASE + FLASH_BYTES and fs_end > BANK_START_XIP:
            raise RuntimeError(
                "OTA_LAB_OVERLAP_BLOCKED: LittleFS 0x%08X..0x%08X "
                "overlaps config sectors 0x%08X..0x%08X"
                % (fs_start, fs_end, BANK_START_XIP, XIP_BASE+FLASH_BYTES)
            )
    if ota_lab:
        if (fs_start,fs_end) != (LAB_FS_START, LAB_EEPROM_SYMBOL):
            raise RuntimeError(
                "OTA LAB FLASH PARTITION MISMATCH: FS=(%r,%r), "
                "expected (0x%08X,0x%08X)"
                % (fs_start, fs_end, LAB_FS_START, LAB_EEPROM_SYMBOL)
            )
        print("OTA_LAB_LAYOUT PASS: FS=0x%08X..0x%08X, "
              "A/B configs=0x10FFE000..0x11000000" % (fs_start,fs_end))
    size=bin_file.stat().st_size
    max_size = min(BANK_START, (fs_start-XIP_BASE) if fs_start else BANK_START)
    if size >= max_size:
        raise RuntimeError(
            "Firmware binary overlaps LittleFS or config: %d bytes >= %d"
            % (size, max_size)
        )
    print("FLASH_LAYOUT PASS: binary=%dB bank0=0x%06X bank1=0x%06X"
          % (size, BANK_START, FLASH_BYTES-4096))

env.AddPostAction(env.subst("$BUILD_DIR") + "/" + env.subst("$PROGNAME") + ".bin", verify_layout)
