#!/usr/bin/env python3
"""Read the last PB626 retained-DRAM SPL diagnostic from RTC GP4.

Run as root after a cold fallback. This is read-only: it opens /dev/mem with
O_RDONLY and never writes to the RTC or eMMC.
"""
import mmap
import os
import struct
import sys

MMIO_PAGE = 0x01C20000
MMIO_SIZE = 0x1000
RTC_GP4_OFFSET = 0xD30
TAG = 0x50425200

CODES = {
    1: "resume magic observed",
    2: "SPL header mismatch / FEL image",
    3: "cpu_resume address out of range or unaligned",
    4: "DRAM geometry mismatch",
    5: "saved ZQ value out of range",
    6: "resume metadata rejected",
    7: "DCR command/rank geometry mismatch",
    8: "DRAM pad retention flag was not set; SPL fell back to cold boot",
    9: "DRAM pad retention confirmed",
    10: "DRAM controller restore and DQS training started",
    11: "DRAM restore/training failed; watchdog recovery follows",
    12: "DRAM restore/training completed",
    13: "CPU resume state was invalid; watchdog recovery follows",
    14: "SPL reached the cpu_resume handoff",
    15: "cpu_resume unexpectedly returned to SPL",
}

def decode(value):
    if value & 0xffffff00 != TAG:
        return None, None
    code = value & 0xff
    return code, CODES.get(code, "unknown diagnostic code")

def main():
    if os.geteuid() != 0:
        raise SystemExit("Run as root to read /dev/mem")
    fd = os.open("/dev/mem", os.O_RDONLY | getattr(os, "O_SYNC", 0))
    try:
        with mmap.mmap(fd, MMIO_SIZE, flags=mmap.MAP_SHARED,
                       prot=mmap.PROT_READ, offset=MMIO_PAGE) as mm:
            value = struct.unpack_from("<I", mm, RTC_GP4_OFFSET)[0]
    finally:
        os.close(fd)

    print("RTC GP4: 0x%08x" % value)
    code, description = decode(value)
    if code is None:
        print("No PB626 resume diagnostic marker is present.")
        return 1
    print("Resume diagnostic %d: %s" % (code, description))
    return 0

if __name__ == "__main__":
    sys.exit(main())
