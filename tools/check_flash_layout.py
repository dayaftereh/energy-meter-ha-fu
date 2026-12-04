"""PlatformIO post-build guard for two final RP2040 flash config sectors."""
from pathlib import Path
import subprocess

Import("env")

FLASH_BYTES = 16 * 1024 * 1024
BANK_START = FLASH_BYTES - 2 * 4096
EEPROM_SYMBOL = 0x10000000 + FLASH_BYTES - 4096

def verify_layout(source, target, env):
    elf = Path(env.subst("$BUILD_DIR")) / (env.subst("$PROGNAME") + ".elf")
    bin_file = Path(str(target[0]))
    nm = str(Path(env.PioPlatform().get_package_dir("toolchain-rp2040-earlephilhower")) / "bin" / "arm-none-eabi-nm.exe")
    output = subprocess.check_output([nm, str(elf)], text=True, errors="replace")
    matches = [
        int(row.split()[0], 16)
        for row in output.splitlines()
        if row.split() and row.split()[-1] == "_EEPROM_start"
    ]
    if matches != [EEPROM_SYMBOL]:
        raise RuntimeError(
            "Unsafe RP2040 config layout: _EEPROM_start=%r, expected 0x%08X. "
            "Do not change board_upload.maximum_size from 16777216."
            % (matches, EEPROM_SYMBOL)
        )
    size = bin_file.stat().st_size
    if size >= BANK_START:
        raise RuntimeError(
            "Firmware binary overlaps dual configuration banks: %d bytes >= %d"
            % (size, BANK_START)
        )
    print("FLASH_LAYOUT PASS: binary=%dB bank0=0x%06X bank1=0x%06X"
          % (size, BANK_START, FLASH_BYTES-4096))

env.AddPostAction(env.subst("$BUILD_DIR") + "/" + env.subst("$PROGNAME") + ".bin", verify_layout)
