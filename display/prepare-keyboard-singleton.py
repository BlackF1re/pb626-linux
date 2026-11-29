#!/usr/bin/env python3
"""Claim a single keyboard per X server in the pinned Matchbox source."""
import pathlib
import re
import sys

p = pathlib.Path(sys.argv[1]) / "src/matchbox-keyboard-ui.c"
s = p.read_text()
pattern = r"(?m)^([ \t]*ui->xwin_root\s*=\s*RootWindow\s*\(\s*ui->xdpy,\s*ui->xscreen\s*\);[^\S\n]*)$"
if len(re.findall(pattern, s)) != 1:
    raise SystemExit("Unknown Matchbox X root initialization")
addition = r"""
  /* The X server releases this selection when the client disconnects.
   * Serialize concurrent claims; no stale PID or filesystem lock. */
  {
    Atom singleton = XInternAtom(ui->xdpy, "_PB626_KEYBOARD_SINGLETON", False);
    Window owner;
    XGrabServer(ui->xdpy);
    if (XGetSelectionOwner(ui->xdpy, singleton) != None)
      {
        XUngrabServer(ui->xdpy);
        XCloseDisplay(ui->xdpy);
        exit(0);
      }
    owner = XCreateSimpleWindow(ui->xdpy, ui->xwin_root, 0, 0, 1, 1, 0, 0, 0);
    XSetSelectionOwner(ui->xdpy, singleton, owner, CurrentTime);
    if (XGetSelectionOwner(ui->xdpy, singleton) != owner)
      {
        XUngrabServer(ui->xdpy);
        XCloseDisplay(ui->xdpy);
        exit(1);
      }
    XUngrabServer(ui->xdpy);
    XSync(ui->xdpy, False);
  }
"""
p.write_text("#include <stdlib.h>\n" + re.sub(pattern, lambda m: m.group(1) + "\n" + addition, s, count=1))
