#!/usr/bin/env python3
"""Integrate the fixed downstream gesture sources after the pinned patch stack.
Fail closed on upstream drift; never alter the upstream checkout or HID copy.
"""
from pathlib import Path
import shutil
import sys
root = Path(sys.argv[1])
source = Path(__file__).resolve().parent.parent / "display/kaarne"
for name in ("pb626-gesture.h", "pb626-gesture-x11.h", "pb626-page-gestures.inc", "pb626-picker-gestures.inc", "pb626-touch-gestures.inc"):
    shutil.copyfile(source / name, root / "src" / name)
shutil.copyfile(source / "kaarne-touch-gestures-symbolic.svg", root / "data/icons/KaarneUI/scalable/actions/kaarne-touch-gestures-symbolic.svg")
def edit(path, pairs):
    p = root / path
    s = p.read_text()
    for old, new in pairs:
        if s.count(old) != 1:
            raise SystemExit(f"gesture integration anchor changed: {path}: {old!r}")
        s = s.replace(old, new)
    p.write_text(s)
edit("src/shell.c", [
    ('static void click(Shell *s,XButtonEvent *e,int press){\n',
     '#include "pb626-page-gestures.inc"\nstatic void click(Shell *s,XButtonEvent *e,int press){\n    if(pg_page_event(s,e,press))return;\n'),
    ('    case MotionNotify:\n', '    case MotionNotify:\n        if(pg_page_motion(s,&e->xmotion))break;\n'),
    ('    case ConfigureNotify:\n', '    case ConfigureNotify:\n        if(e->xconfigure.window==s->root)pg_page_cancel(s);\n'),
    ('    case FocusOut:', '    case FocusOut:pg_page_cancel(s);'),
])
edit("src/keyboard.c", [
    ('    k.strut = atom(&k, "_NET_WM_STRUT");',
     '    XSetSelectionOwner(k.display, k.command, k.window, CurrentTime);\n'
     '    XChangeProperty(k.display, k.root, k.command, XA_WINDOW, 32, PropModeReplace,\n'
     '                    (unsigned char *)&k.window, 1);\n'
     '    k.strut = atom(&k, "_NET_WM_STRUT");'),
    ('static void process(Keyboard *k, XEvent *e) {\n',
     '#include "pb626-touch-gestures.inc"\nstatic void process(Keyboard *k, XEvent *e) {\n    if(tg_event(k,e))return;\n'),
    ('    k.loop = g_main_loop_new(NULL, FALSE);', '    tg_init(&k);\n    k.loop = g_main_loop_new(NULL, FALSE);'),
    ('if(!k.disconnected){release_spares(&k);XCloseDisplay(k.display);}',
     'if(!k.disconnected){tg_shutdown(&k);release_spares(&k);XCloseDisplay(k.display);}'),
])

edit("src/file-picker.c", [
    ('static int choose(Picker *p,int i){', '#include "pb626-picker-gestures.inc"\nstatic int choose(Picker *p,int i){'),
    ('ExposureMask|StructureNotifyMask|KeyPressMask|ButtonPressMask|ButtonReleaseMask',
     'ExposureMask|StructureNotifyMask|KeyPressMask|ButtonPressMask|ButtonReleaseMask|Button1MotionMask'),
    ('        XEvent e;XNextEvent(p.d,&e);', '        XEvent e;XNextEvent(p.d,&e);\n        if(pg_picker_event(&p,&e)){pressed=-1;continue;}'),
])
