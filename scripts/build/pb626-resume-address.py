#!/usr/bin/env python3
"""Extract exact physical ARM cpu_resume for PB626's linear mapping."""
import pathlib
import re
import sys

symbols = pathlib.Path(sys.argv[1]).read_text().splitlines()
config = pathlib.Path(sys.argv[2]).read_text()
offset = re.findall(r"^CONFIG_PAGE_OFFSET=(0x[0-9a-fA-F]+)$", config, re.M)
if len(offset) != 1 or int(offset[0], 16) != 0xc0000000:
    raise SystemExit("Unexpected ARM PAGE_OFFSET")
if "CONFIG_ARM_PATCH_PHYS_VIRT=y" not in config.splitlines():
    raise SystemExit("Expected ARM physical/virtual patching")
matches = [int(line.split()[0], 16) for line in symbols
           if len(line.split()) == 3 and line.split()[2] == "cpu_resume"
           and line.split()[1] in ("T", "t")]
if len(matches) != 1:
    raise SystemExit("Missing or ambiguous cpu_resume")
addr = matches[0] - int(offset[0], 16) + 0x40000000
if not 0x40008000 <= addr < 0x50000000 or addr % 4:
    raise SystemExit("cpu_resume outside the PB626 ARM linear mapping")
print("0x%08x" % addr)
