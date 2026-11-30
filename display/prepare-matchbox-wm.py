#!/usr/bin/env python3
"""Apply the EWMH fallback to the pinned Debian Matchbox source."""
import pathlib
import re
import sys

path = pathlib.Path(sys.argv[1])
s = path.read_text()
start = s.index("wm_make_new_client(Wm *w, Window win)")
prefix, code = s[:start], s[start:]
# MWM hints describe decorations, not window type. Preserve explicit types
# and WM_TRANSIENT_FOR; apply decoration flags after classification.
old = re.compile(r"(?m)^([ \t]*)if \(\(mwm_flags = mwm_get_decoration_flags\(w, win\)\)\)\s*\{.*?dbg\([^;]+;\s*\}", re.S)
code, count = old.subn("", code, count=1)
if count != 1:
    raise SystemExit("Matchbox decoration heuristic not found")
code, count = re.subn(r"(?m)^[ \t]*c->flags \^= mwm_flags;[ \t]*\n", "", code, count=1)
if count != 1:
    raise SystemExit("Matchbox normal-type decoration anchor not found")
anchor = "   /* We do this now as really needs to know window type */"
if code.count(anchor) != 1:
    raise SystemExit("Matchbox client classification anchor not found")
code = code.replace(anchor, "   mwm_flags = mwm_get_decoration_flags(w, win);\n   c->flags |= mwm_flags;\n\n" + anchor)
code = re.sub(r"(?m)^(\s*Window\s+trans_win);", r"\1 = None;", code, count=1)
path.write_text(prefix + code)
