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

# Matchbox's original dock policy gives vertical panels the entire height
# and shortens horizontal panels. Honor the explicit EWMH partial strut
# instead; ordinary legacy panels keep the original policy.
dock = path.with_name("dockbar_client.c")
header = path.with_name("dockbar_client.h")
d = dock.read_text()
h = header.read_text()
helper = r"""
/* Read a single-edge partial reservation. Its edge distance includes any
 * outer dock, whereas the client's thickness is its own width/height. */
Bool
dockbar_client_partial(Client *c, Bool apply)
{
  Wm *w = c->wm;
  Atom prop = XInternAtom(w->dpy, "_NET_WM_STRUT_PARTIAL", False);
  Atom actual;
  int format, edge = -1, i, thick, distance, start, end, limit;
  unsigned long n = 0, left = 0, *v;
  unsigned char *data = NULL;
  int x, y, width, height, flag;
  if (XGetWindowProperty(w->dpy, c->window, prop, 0, 12, False,
                         XA_CARDINAL, &actual, &format, &n, &left, &data) != Success
      || actual != XA_CARDINAL || format != 32 || n != 12 || left || !data)
    { if (data) XFree(data); return False; }
  v = (unsigned long *)data;
  for (i = 0; i < 4; i++)
    if (v[i]) { if (edge >= 0) goto invalid; edge = i; }
  if (edge < 0) goto invalid;
  limit = edge < 2 ? w->dpy_height : w->dpy_width;
  if (v[edge] > (unsigned long)(edge < 2 ? w->dpy_width : w->dpy_height)
      || v[4 + edge * 2] > v[5 + edge * 2]
      || v[5 + edge * 2] >= (unsigned long)limit) goto invalid;
  distance = (int)v[edge];
  start = (int)v[4 + edge * 2]; end = (int)v[5 + edge * 2];
  thick = edge < 2 ? c->width : c->height;
  if (thick <= 0 || thick > distance) goto invalid;
  switch (edge) {
    case 0: x = distance-thick; y=start; width=thick; height=end-start+1; flag=CLIENT_DOCK_WEST; break;
    case 1: x = w->dpy_width-distance; y=start; width=thick; height=end-start+1; flag=CLIENT_DOCK_EAST; break;
    case 2: x=start; y=distance-thick; width=end-start+1; height=thick; flag=CLIENT_DOCK_NORTH; break;
    default: x=start; y=w->dpy_height-distance; width=end-start+1; height=thick; flag=CLIENT_DOCK_SOUTH; break;
  }
  if (apply) {
    c->x=x; c->y=y; c->width=width; c->height=height;
    c->flags &= ~(CLIENT_DOCK_WEST|CLIENT_DOCK_EAST|CLIENT_DOCK_NORTH|CLIENT_DOCK_SOUTH);
    c->flags |= flag;
  }
  XFree(data);
  return True;
invalid:
  XFree(data);
  return False;
}
"""
anchor = "static int dockbar_client_orientation_calc(Client *c);"
assert d.count(anchor) == 1
d = d.replace(anchor, '#include <X11/Xatom.h>\n' + helper + "\n" + anchor)
anchor = "   c->flags        = dockbar_client_orientation_calc(c);"
assert d.count(anchor) == 1
d = d.replace(anchor, anchor + "\n   dockbar_client_partial(c, True);")
anchor = "  /* XXX - we should check for overlapping"
assert d.count(anchor) == 1
d = d.replace(anchor, """  if (dockbar_client_partial(c, True))
    {
      XSetWindowBorderWidth(w->dpy, c->window, 0);
      return;
    }

""" + anchor)
anchor = "Client* dockbar_client_new (Wm *w, Window win);"
assert h.count(anchor) == 1
h = h.replace(anchor, anchor + "\nBool dockbar_client_partial(Client *c, Bool apply);")
dock.write_text(d)
header.write_text(h)
# Do not apply the legacy incremental geometry adjustments to explicit
# docks: they would change their thickness and/or overwrite their corners.
s = path.read_text()
a = s.index("wm_update_layout(Wm")
b = s.index("/* Handle dialog centering etc */", a)
before = s[:a]
layout = s[a:b]
after = s[b:]
anchor = "     if (p == client_changed)\n       continue;"
assert layout.count(anchor) == 1
layout = layout.replace(anchor, anchor + """
     if (p->type == MBCLIENT_TYPE_PANEL && dockbar_client_partial(p, False))
       continue;
     if (client_changed->type == MBCLIENT_TYPE_PANEL
         && !(client_changed->flags & CLIENT_DOCK_TITLEBAR)
         && p->type == MBCLIENT_TYPE_APP)
       continue;""")
# Re-apply exact positions after every panel/toolbar transition.
layout += """
 stack_enumerate(w, p)
   {
     if (p != client_changed && p->mapped && p->type == MBCLIENT_TYPE_PANEL
         && dockbar_client_partial(p, True))
       {
         p->move_resize(p);
         client_deliver_config(p);
       }
   }

 /* Recompute maximized clients from current reservations. Incremental
  * offsets depend on transition order when several docks share an edge. */
 if (client_changed->type == MBCLIENT_TYPE_PANEL
     && !(client_changed->flags & CLIENT_DOCK_TITLEBAR))
   stack_enumerate(w, p)
     {
       if (p->type != MBCLIENT_TYPE_APP || (p->flags & CLIENT_FULLSCREEN_FLAG))
         continue;
       p->configure(p);
       if (p->width < 1) p->width = 1;
       if (p->height < 1) p->height = 1;
       p->move_resize(p);
       client_deliver_config(p);
       client_buttons_delete_all(p);
       theme_pixmap_cache_clear_all(w->mbtheme);
       main_client_redraw(p, False);
     }

 """
path.write_text(before + layout + after)
