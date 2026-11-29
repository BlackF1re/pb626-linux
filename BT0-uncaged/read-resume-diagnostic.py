#!/usr/bin/env python3
"""Read native PB626 AXP209 resume diagnostics through the kernel."""
from pathlib import Path
import sys

TAG = 0x80
MASK = 0xe0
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
    16: "kernel preparing unarmed record",
    17: "kernel committed resume record; SPL progress not recorded",
    18: "kernel aborted suspend and invalidated record",
    19: "SPL found no committed record after kernel arm",
    20: "PMIC record CRC, geometry or paired address rejected",
    21: "SPL PMIC cache read or consume failed",
}

def decode(value):
    if not 0 <= value <= 255 or value & MASK != TAG:
        return None, None
    code = value & 0x1f
    return code, CODES.get(code, "unknown diagnostic code")

def main():
    path = Path("/sys/bus/i2c/devices/0-0034/pb626_resume_diag")
    try:
        value = int(path.read_text().strip(), 0)
    except (OSError, ValueError) as exc:
        print("AXP209 resume diagnostic unavailable:", exc, file=sys.stderr)
        return 2
    print("AXP209 resume diagnostic: 0x%02x" % value)
    code, description = decode(value)
    if code is None:
        print("No PB626 resume diagnostic marker is present.")
        return 1
    print("Resume diagnostic %d: %s" % (code, description))
    return 0

if __name__ == "__main__":
    sys.exit(main())
