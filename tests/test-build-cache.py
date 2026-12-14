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
         "board/megi/elan-emmc-backup.fragment", "scripts/build/build-megi-variants.sh")
excludes(ld, "board/**", "elan-emmc-native.fragment", "elan-charge.fragment")
includes(nd, "BT0-uncaged/kernel-entry.S", "scripts/installer/pb626-layout.json",
         "scripts/build/build-kaarne-native.sh", "scripts/build/build-koreader-package.sh")
excludes(nd, "'scripts/**'", "'tests/**'", "'scripts/installer/**'", "scripts/windows/", "'diagnostics/**'")
includes(nd, "diagnostics/pb626-*", "diagnostics/probe-device.sh", "diagnostics/inspect-live.sh")
excludes(nd, "diagnostics/README.md", "scripts/experiments/", "scripts/fel/")
for profile in ("renderer", "charge", "xorg", "matchbox"):
    key = cache_key(production, "pb626-native-" + profile + "-")
    includes(key, "debian-base/SHA256SUMS", "scripts/build/compile-debian-native.sh")
    assert "debian-compiled-cache/" + profile in production
excludes(cache_key(production, "pb626-native-xorg-"), "pb626-charge.c", "kaarne")
excludes(cache_key(production, "pb626-native-matchbox-"), "pb626-epd.c", "pb626-charge.c")
includes(cache_key(production, "pb626-native-charge-"), "boot/debian/pb626-charge.c",
         "display/kaarne/pb626-battery-sample.h", "display/kaarne/pb626-fuel-gauge.h")
for workflow, kind in ((production, "production"), (lab, "lab")):
    key = cache_key(workflow, "pb626-ccache-" + kind + "-")
    assert "CCACHE_COMPILERCHECK: content" in workflow
    assert "CCACHE_MAXSIZE: 300M" in workflow
    # Fallback is allowed only for compiler objects, never for ready binaries.
    for prefix in re.findall(r"restore-keys: \|\n\s+([^\n]+)", workflow):
        assert prefix.startswith("pb626-ccache-" + kind + "-"), prefix
# Packaging may overlap independent checks, but no successful full build
# may omit any of them. The SPL model is still an assembly dependency.
assembly = production.split("\n  windows-kit:\n", 1)[1].split("\n  windows-kit-check:\n", 1)[0]
gate = production.split("\n  qualification:\n", 1)[1]
def job_needs(section):
    return set(re.search(r"^    needs: \[([^\n]+)\]", section, re.M).group(1).split(", "))
assert job_needs(assembly) == {"debian-native", "recovery", "fel-host", "bootloader", "windows-host"}
assert {"host-checks", "restore-checks", "windows-powershell51", "windows-kit", "windows-kit-check"} <= job_needs(gate)
assert 'if: ${{ always() }}' in gate
assert 'if v != "success"' in gate
assert "if bad:" in gate and "raise SystemExit" in gate
# Also parse the script passed to the ARM chroot, not just its outer shell.
recipe = (ROOT / "scripts/build/compile-debian-native.sh").read_text()
body = recipe.split("in_build /bin/bash -euc '", 1)[1].split("\n' bash", 1)[0]
subprocess.run(["bash", "-n"], input=body, text=True, check=True)
# Catch stale root paths after moving internal scripts. Generate old names
# from the current directories instead of maintaining a second manifest.
for directory in ("scripts/build", "scripts/experiments", "scripts/fel", "diagnostics"):
    for current in (ROOT / directory).iterdir():
        if not current.is_file() or directory == "diagnostics" and not current.name.endswith(".sh"):
            continue
        old = "scripts/" + current.name
        if (ROOT / old).exists():
            raise AssertionError(f"Obsolete duplicate path: {old}")
        result = subprocess.run(
            ["git", "grep", "-n", "-F", old, "--", ".github/workflows", "BT0-uncaged",
             "scripts", "hardware-lab", "diagnostics", "tests", "board",
             ":!hardware-lab/results/**", ":!tests/test-build-cache.py", ":!*.md"],
            cwd=ROOT, capture_output=True, text=True)
        if result.returncode != 1:
            raise AssertionError((old, result.stdout, result.stderr))
print("PASS build cache boundaries, relocated paths and embedded native recipe syntax")


# Ordered GitHub push filters: use GitHub's *, ** and negative-path semantics
# for representative changes. Keep this small and dependency-free.
def push_patterns(workflow):
    section = workflow.split("\n  push:\n", 1)[1].split("\n  workflow_dispatch:", 1)[0]
    return re.findall(r"^      - '([^']+)'$", section, re.M)

def matches(pattern, path):
    parts = re.split(r"(\*\*/|\*\*|\*)", pattern)
    regex = "".join({"**/": "(?:.*/)?", "**": ".*", "*": "[^/]*"}.get(p, re.escape(p)) for p in parts)
    return re.fullmatch(regex, path) is not None

def triggers(workflow, path):
    matched = False
    for pattern in push_patterns(workflow):
        negative = pattern.startswith("!")
        if matches(pattern[1:] if negative else pattern, path):
            matched = not negative
    return matched

documentation = (WORKFLOWS / "documentation.yml").read_text()
ci = (WORKFLOWS / "ci.yml").read_text()
experiments = (WORKFLOWS / "experiments.yml").read_text()
restore = (WORKFLOWS / "restore.yml").read_text()
bootloader = (WORKFLOWS / "source-bootloader.yml").read_text()
assert not (WORKFLOWS / "request-firmware.yml").exists()
for workflow in (production, lab, ci, documentation, restore, bootloader, experiments):
    group = re.search(r"^  group: (.+)$", workflow, re.M).group(1)
    assert "github.sha" not in group and "github.run_id" not in group
    assert "github.ref" in group and "cancel-in-progress: true" in workflow
assert "inputs.experiment" in re.search(r"^  group: (.+)$", experiments, re.M).group(1)
assert "github.workflow" in re.search(r"^  group: (.+)$", ci, re.M).group(1)
assert "github.workflow" in re.search(r"^  group: (.+)$", restore, re.M).group(1)
assert "github.workflow" in re.search(r"^  group: (.+)$", bootloader, re.M).group(1)
for path, expected in {
    "README.md": (False, False, False, True),
    "docs/developer/BUILD.md": (False, False, False, True),
    "docs/research/DVFS.md": (False, False, False, True),
    "docs/assets/banner.webp": (False, False, False, False),
    "BT0-uncaged/RESUME.md": (False, False, False, True),
    "display/README.md": (False, False, False, True),
    "board/megi/README.md": (False, False, False, True),
    "boot/debian/README.md": (False, False, False, True),
    "boot/debian/rootfs/usr/share/doc/example/README.md": (True, False, False, True),
    "display/matchbox/PB626/README.md": (True, False, False, True),
    "tests/test-docs.py": (False, False, False, True),
    "docs/user/INSTALL.md": (True, False, False, True),
    "diagnostics/README.md": (True, False, False, True),
    "scripts/restore/README.md": (True, False, False, True),
    "hardware-lab/README.md": (False, True, False, True),
    "display/pb626-epd.c": (True, False, False, False),
    "board/megi/elan-emmc-native.fragment": (True, False, False, False),
    "board/megi/elan.fragment": (True, True, False, False),
    "patches/kaarne-pb626.patch": (True, False, False, False),
    "patches/suspend/sun5i-pm-deep-suspend.patch": (True, True, False, False),
    "hardware-lab/kernel.patch": (False, True, False, False),
    "hardware-lab/results/2026-12-10/dvfs-summary.csv": (False, False, True, False),
    "scripts/build/build-debian-rootfs.sh": (True, False, False, False),
    "scripts/build/build-megi-kernel.sh": (True, True, False, False),
    "scripts/build/kernel-revision": (True, True, False, False),
    "scripts/windows/build-host.sh": (True, True, False, False),
    "scripts/installer/install-direct.py": (True, False, False, False),
    "scripts/fel/prepare-fel-inputs.py": (True, True, False, False),
    "scripts/experiments/audit-epd-footprint.sh": (False, False, True, False),
    "tests/test-build-cache.py": (False, False, True, False),
    "tests/test-a13-pll.py": (True, True, False, False),
    "tests/test-pb626-charge-ceiling.py": (True, True, False, False),
    "tests/run-x11-test.sh": (True, False, False, False),
    ".github/firmware-build-request": (True, False, False, False),
    ".github/hardware-lab-build-request": (False, True, False, False),
}.items():
    actual = tuple(triggers(workflow, path) for workflow in (production, lab, ci, documentation))
    assert actual == expected, (path, actual, expected)
# A documentation-only file must not invalidate a later component build.
# Files copied verbatim into the rootfs/theme are genuine payload inputs.
ordinary_docs = [
    "README.md", "docs/user/INSTALL.md", "docs/developer/BUILD.md",
    "docs/research/DVFS.md", "diagnostics/README.md",
    "diagnostics/pb626-notes.md", "display/README.md",
    "display/kaarne/README.md", "display/hid/README.md",
    "board/megi/README.md", "boot/debian/README.md", "boot/native/README.md",
    "hardware-lab/README.md", "scripts/restore/README.md", "BT0-uncaged/README.md",
]
def matches_hash(patterns, path):
    matched = False
    for pattern in patterns:
        negative = pattern.startswith("!")
        if matches(pattern[1:] if negative else pattern, path):
            matched = not negative
    return matched
for workflow in (production, lab, bootloader,
                 (WORKFLOWS / "fel-host.yml").read_text(),
                 (WORKFLOWS / "windows-host.yml").read_text()):
    for line in workflow.splitlines():
        if "key:" in line and "hashFiles(" in line:
            patterns = re.findall(r"'([^']+)'", re.search(r"hashFiles\(([^)]*)\)", line)[1])
            for path in ordinary_docs:
                assert not matches_hash(patterns, path), (path, line)
native_patterns = re.findall(r"'([^']+)'", re.search(r"hashFiles\(([^)]*)\)", nd)[1])
assert matches_hash(native_patterns, "boot/debian/rootfs/usr/share/doc/example/README.md")
assert matches_hash(native_patterns, "display/matchbox/PB626/README.md")
print("PASS automatic input routing, cancellation groups and documentation-independent cache keys")

# Keep all workflow entry points and reusable workflows off retired JS runtimes.
# Minimum versions below were checked against each upstream action.yml (node24).
action_minimums = {
    "actions/checkout": (5,),
    "actions/cache": (5,),
    "actions/cache/restore": (5,),
    "actions/cache/save": (5,),
    "actions/setup-python": (6,),
    "actions/upload-artifact": (6,),
    "actions/download-artifact": (7,),
    "msys2/setup-msys2": (2, 31, 0),
}
for workflow in sorted((*WORKFLOWS.glob("*.yml"), *WORKFLOWS.glob("*.yaml"))):
    for action, version in re.findall(
        r"^\s*(?:-\s*)?uses:\s*([^\s@#]+)@v([0-9]+(?:\.[0-9]+)*)\s*(?:#.*)?$",
        workflow.read_text(), re.M,
    ):
        if action in action_minimums:
            assert tuple(map(int, version.split("."))) >= action_minimums[action], (
                workflow.name, action, version, action_minimums[action]
            )
print("PASS supported JavaScript action versions across workflows")
