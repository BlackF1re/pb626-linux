#!/usr/bin/env python3
"""Exercise the actual disposable Kaarne desktop helper; no X or hardware."""
import os
import pathlib
import subprocess
import sys
import tempfile

helper = str(pathlib.Path(sys.argv[1]).resolve())
with tempfile.TemporaryDirectory() as tmp:
    root = pathlib.Path(tmp)
    env = dict(os.environ, HOME=tmp, XDG_DATA_HOME=str(root / "data"),
               XDG_DATA_DIRS=str(root / "system"), XDG_CONFIG_HOME=str(root / "config"),
               XDG_CACHE_HOME=str(root / "cache"), LC_ALL="C.UTF-8")
    env.pop("KAARNE_DISABLE_RASTER_CACHE", None)
    tag = "@kaarne-frontlight-on"

    def svg(theme, width):
        base = root / "data" / "icons" / theme
        icons = base / "scalable" / "actions"
        icons.mkdir(parents=True, exist_ok=True)
        (base / "index.theme").write_text(
            "[Icon Theme]\nName=Test\nDirectories=scalable/actions\n"
            "[scalable/actions]\nSize=48\nType=Scalable\nMinSize=16\nMaxSize=128\n")
        source = icons / (tag[1:] + "-symbolic.svg")
        source.write_text(f'<svg xmlns="http://www.w3.org/2000/svg" width="48" height="48">'
                          f'<rect width="{width}" height="48" fill="black"/></svg>')
        return source

    def run(theme, disabled=False):
        settings = dict(env, KAARNE_ICON_THEME=theme)
        if disabled:
            settings["KAARNE_DISABLE_RASTER_CACHE"] = "1"
        data = subprocess.check_output([helper, "icons", tag], env=settings)
        assert len(data) == 2305 and data[0] == 1
        return data

    def coverage(data):
        return sum(value >> 4 == 15 for value in data[1:])

    svg("first", 24)
    svg("second", 12)
    expected = run("first", True)
    assert coverage(expected) == 48 * 24
    assert run("first") == expected
    cache = root / "cache" / "kaarne" / "raster-v1"
    slots = list(cache.iterdir())
    assert len(slots) == 1 and slots[0].stat().st_size == 2432
    slot = slots[0]
    original = slot.read_bytes()
    assert run("first") == expected and slot.read_bytes() == original
    damaged = bytearray(original)
    damaged[-1] ^= 1
    slot.write_bytes(damaged)
    assert run("first") == expected and slot.read_bytes() == original
    second = run("second", True)
    assert coverage(second) == 48 * 12 and second != expected
    assert run("second") == second
    svg("first", 36)
    changed = run("first", True)
    assert coverage(changed) == 48 * 36 and changed != expected
    assert run("first") == changed and run("first") == changed
    assert len(list(cache.iterdir())) <= 128
print("Icon raster cache: exact bytes, corruption recovery, source change and pack override OK")
