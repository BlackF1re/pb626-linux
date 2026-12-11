# USB input peripherals (experimental)

Settings / USB / Input device (HID) disconnects the previous data session. The
device list appears only in HID mode. Choose Keyboard, Touchpad or Controller
to launch a native full-screen interface. Graphics tablet is explicitly not
implemented. Device settings contains the keyboard page button behavior,
touchpad sensitivity/acceleration/scroll/pinch and physical button behavior,
and controller button mappings (0 disabled, 1–16 HID button).

The existing system keyboard's layout and height preferences are reused.
Portrait keyboard is at the bottom, landscape uses the full area below the exit
header. The touchpad surface and controller are static during gestures. The
Home or Menu physical button exits on press; alternatively hold the muted back
control for 650 ms, starting inside it and remaining inside.

No keyboard data is accepted from scripts, no macro engine or autorun.

One fixed HID function is enumerated at a time, to stay within the MUSB
endpoint budget. Keyboard uses standard physical usages: the host layout must
match the reader layout; Unicode-only symbols without a physical mapping are
not transmitted. Touchpad sends relative mouse events, with two-finger scroll
and pinch represented by Ctrl+wheel (application support varies); not a Windows
Precision Touchpad.

Controller uses two digital axes and 16 generic buttons, not XInput/Xbox
emulation. It supports two simultaneous contacts, matching the ELAN driver's
hardware limit.

The existing privileged USB controller serializes gadget operations. An
on-demand session lease owns the function and authorizes the reader's temporary
HID character node. The UI is unprivileged; the root helper does not accept
commands through the lease pipe. EOF restores the idle HID selection, including
after GUI termination. Other USB modes require the session to be closed first.

Boot defaults to authenticated ACM and never automatically starts HID. Recovery
gadget unchanged. On loss of focus, disconnect, or exit the UI stops, attempts
neutral reports and closes the lease. Physical power behavior stays
system-owned.

The build checks the actual pinned keyboard adapter, descriptor generator,
compiled settings schema and UI self-test. Physical MUSB enumeration,
two-touch gestures, button routing, hot-unplug, sleep/lock and host
compatibility still require on-device qualification.

The full-screen surface intentionally hides the regular desktop panels, avoiding accidental navigation and making room for the controller and keyboard. A muted back control and physical Home/Menu provide exit. The gesture classifier waits for both sequential contact updates before choosing scroll versus pinch.

The USB selector uses native radio controls and a compact conditional device list; only work areas too short for that layout use the general paginated form. Controller controls occupy the lower part of the portrait screen and the available landscape area. Real X11 layout checks run without opening any HID node or USB session, in both orientations, and check bounds, disjoint hit targets and the exit capture rule.

### Optional touchpad trace diagnostics

From the reader's normal graphical session, explicitly launch
`/usr/libexec/pb626/hid-ui --record-pad /path/to/new-trace.txt` instead of
starting another HID UI. This uses the ordinary touchpad session lease and
preferences. Only touchpad contact coordinates, X timestamps, event source,
pacing ticks and physical button actions are recorded; no keyboard events, USB
payloads or other application data. The file is created with mode 0600 and is
never overwritten.

Recording ends after 20,000 records, on resize, or when the session exits.
Recording can perturb timing and should only be used for diagnosis; regular
operation does not open a trace file.

`hid-ui --replay-pad /path/to/trace.txt` reads that versioned text trace and
prints the generated HID reports in hexadecimal, with no X display, USB access,
privileges, preferences or actual mouse/keyboard action. It preserves the
recorded event and tick order, not wall-clock delays. It does not model USB
backpressure; the existing busy-endpoint self-test covers that separately.
Initial and final neutral reports from the USB session are not included.

Keep traces private unless deliberately sharing them for analysis.
