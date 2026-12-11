#!/usr/bin/env python3
from pathlib import Path
import subprocess
import sys
import tempfile

script = Path(__file__).resolve().parents[1] / "scripts/build/pb626-resume-address.py"
with tempfile.TemporaryDirectory() as tmp:
    config = Path(tmp) / ".config"
    symbols = Path(tmp) / "System.map"
    config.write_text("CONFIG_PAGE_OFFSET=0xC0000000\nCONFIG_ARM_PATCH_PHYS_VIRT=y\n")
    def run(data):
        symbols.write_text(data)
        return subprocess.run([sys.executable, str(script), str(symbols), str(config)],
                              capture_output=True, text=True)
    p = run("c0012340 T cpu_resume\n")
    assert p.returncode == 0 and p.stdout.strip() == "0x40012340", p.stderr
    for data in ("", "c0012340 T cpu_resume\nc0012344 T cpu_resume\n",
                 "c0000100 T cpu_resume\n", "c0012341 T cpu_resume\n",
                 "d0000000 T cpu_resume\n", "c0012340 D cpu_resume\n"):
        assert run(data).returncode != 0, data
print("Paired ARM resume symbol extraction checks passed")
