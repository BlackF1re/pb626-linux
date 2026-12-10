#!/usr/bin/env python3
"""Guard cache isolation and exact-key component dependencies without GitHub APIs."""
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parents[1]
WORKFLOWS = ROOT / ".github/workflows"
production = (WORKFLOWS / "megi-fel.yml").read_text()
lab = (WORKFLOWS / "hardware-lab.yml").read_text()


def cache_key(workflow, prefix):
    keys = [line.strip() for line in workflow.splitlines()
            if line.strip().startswith("key: " + prefix)]
    assert len(keys) == 1, (prefix, keys)
    return keys[0]


def includes(key, *paths):
    for path in paths:
        assert "'" + path + "'" in key, (path, key)


def excludes(key, *patterns):
    for pattern in patterns:
        assert pattern not in key, (pattern, key)


pk = cache_key(production, "pb626-megi-kernel-")
lk = cache_key(lab, "pb626-hardware-lab-kernel-")
ld = cache_key(lab, "pb626-hardware-lab-dtb-")
nd = cache_key(production, "pb626-native-content-")
excludes(pk, "board/", "hardware-lab/")
excludes(lk, "board/")
includes(lk, "hardware-lab/kernel.patch")
includes(ld, "board/megi/common.fragment", "board/megi/elan.fragment",
         "board/megi/elan-emmc-backup.fragment", "scripts/build-megi-variants.sh")
excludes(ld, "board/**", "elan-emmc-native.fragment", "elan-charge.fragment")
includes(nd, "BT0-uncaged/kernel-entry.S", "scripts/installer/pb626-layout.json",
         "scripts/build-kaarne-native.sh", "scripts/build-koreader-package.sh")
excludes(nd, "'scripts/**'", "'tests/**'", "'scripts/installer/**'", "scripts/windows/")
for profile in ("renderer", "charge", "xorg", "matchbox"):
    key = cache_key(production, "pb626-native-" + profile + "-")
    includes(key, "debian-base/SHA256SUMS", "scripts/compile-debian-native.sh")
    assert "debian-compiled-cache/" + profile in production
excludes(cache_key(production, "pb626-native-xorg-"), "pb626-charge.c", "kaarne")
excludes(cache_key(production, "pb626-native-matchbox-"), "pb626-epd.c", "pb626-charge.c")
includes(cache_key(production, "pb626-native-charge-"), "boot/debian/pb626-charge.c")
for workflow, kind in ((production, "production"), (lab, "lab")):
    key = cache_key(workflow, "pb626-ccache-" + kind + "-")
    assert "CCACHE_COMPILERCHECK: content" in workflow
    assert "CCACHE_MAXSIZE: 300M" in workflow
    # Fallback is allowed only for compiler objects, never for ready binaries.
    for prefix in re.findall(r"restore-keys: \|\n\s+([^\n]+)", workflow):
        assert prefix.startswith("pb626-ccache-" + kind + "-"), prefix
# Also parse the script passed to the ARM chroot, not just its outer shell.
recipe = (ROOT / "scripts/compile-debian-native.sh").read_text()
body = recipe.split("in_build /bin/bash -euc '", 1)[1].split("\n' bash", 1)[0]
subprocess.run(["bash", "-n"], input=body, text=True, check=True)
print("PASS build cache boundaries and embedded native recipe syntax")
