#!/usr/bin/env python3
import importlib.util
from pathlib import Path

path = Path(__file__).resolve().parents[1] / "BT0-uncaged" / "read-resume-diagnostic.py"
spec = importlib.util.spec_from_file_location("pb626_resume_diag", path)
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)

assert module.decode(0)[0] is None
assert module.decode(0x50425208) == (
    8, "DRAM pad retention flag was not set; SPL fell back to cold boot")
assert module.decode(0x5042520e) == (
    14, "SPL reached the cpu_resume handoff")
assert module.decode(0x504252ff) == (255, "unknown diagnostic code")
print("PB626 resume diagnostic decoding tests passed")
