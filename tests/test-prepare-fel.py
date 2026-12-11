#!/usr/bin/env python3
"""Offline FEL preparation regression; no real SPL, USB or downloads."""
import hashlib
import importlib.util
import sys
import tempfile
from pathlib import Path
from unittest.mock import patch

root = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("prepare", root/"scripts/fel/prepare-fel-inputs.py")
mod = importlib.util.module_from_spec(spec)
spec.loader.exec_module(mod)
sha = lambda data: hashlib.sha256(data).hexdigest()
with tempfile.TemporaryDirectory() as tmp:
    host = Path(tmp)/"host"
    out = Path(tmp)/"out"
    host.mkdir()
    out.mkdir()
    entry = b"fixture entry"
    fel = b"fixture fel"
    spl = b"fixture spl"
    mod.ENTRY_SHA = sha(entry)
    mod.SPL_SHA = sha(spl)
    (host/"direct-entry.bin").write_bytes(entry)
    (host/"sunxi-fel").write_bytes(fel)
    (host/"SHA256SUMS").write_text(f"{sha(entry)}  direct-entry.bin\n{sha(fel)}  sunxi-fel\n")
    (out/"pb626-spl.bin").write_bytes(spl)
    def run(*extra, ok=True):
        with patch.object(sys, "argv", ["prepare", "--host", str(host), "--output", str(out), *extra]):
            try:
                mod.main()
            except SystemExit:
                assert not ok, extra
            else:
                assert ok, extra
    run()
    run()
    (out/"sunxi-fel").write_bytes(b"other")
    run(ok=False)
    run("--trust-local-fel-sha256", sha(b"other"))
    run("--trust-local-fel-sha256", sha(fel), ok=False)
    assert (out/"sunxi-fel").read_bytes() == b"other"
    (out/"direct-entry.bin").write_bytes(b"bad")
    run("--trust-local-fel-sha256", sha(b"other"), ok=False)
print("PASS FEL input provenance and explicit local trust")
