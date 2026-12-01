#!/usr/bin/env python3
"""Claim a single keyboard per X server in the pinned Matchbox source."""
import pathlib
import re
import sys

p = pathlib.Path(sys.argv[1]) / "src/matchbox-keyboard-ui.c"
s = p.read_text()
pattern = r"(?m)^(mb_kbd_ui_realize\(MBKeyboardUI \*ui\)\n\{)$"
if len(re.findall(pattern, s)) != 1:
    raise SystemExit("Unknown Matchbox keyboard realization")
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
        if (!ui->is_daemon && !ui->want_embedding)
          {
            XEvent event = {0};
            event.xclient.type = ClientMessage;
            event.xclient.window = ui->xwin_root;
            event.xclient.message_type = XInternAtom(ui->xdpy, "_MB_IM_INVOKER_COMMAND", False);
            event.xclient.format = 32;
            event.xclient.data.l[0] = MBKeyboardRemoteToggle;
            XSendEvent(ui->xdpy, ui->xwin_root, False, SubstructureNotifyMask, &event);
          }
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
