# PB626 Browser — experimental 0.1

Optional native Debian 13 armhf application. GTK3 and WebKitGTK 4.1 from signed Debian repositories. APT owns engine security updates. No changes to firmware, kernel, Xorg or Kaarne settings.

## Build and install

On Debian 13 armhf (or an ARMv7 container on a host with QEMU/binfmt):
```sh
apt-get update
apt-get install --no-install-recommends build-essential pkg-config dpkg-dev libgtk-3-dev libwebkit2gtk-4.1-dev
sh browser/build-deb.sh /tmp/browser-dist
```
The dedicated Actions workflow builds the ARM package, runs the address parser self-test, validates the desktop entry and uploads the deb and checksum. It is a compilation test, not a physical screen or web compatibility test.

Transfer the deb to the reader and run as administrator:
```sh
apt update
apt -s install --no-install-recommends ./pb626-browser_0.1.0_armhf.deb
apt install --no-install-recommends ./pb626-browser_0.1.0_armhf.deb
```
Launch Web Browser in Kaarne, or pb626-browser from the graphical reader session. Never run the browser as root. If the sandbox fails, inspect kernel namespaces/seccomp and bubblewrap; do not disable sandbox or TLS validation. Remove with apt remove pb626-browser. Cookies/history remain in private XDG data; MTP hosts with access to the entire home must be trusted.

## Scope

WebKit HTML/CSS/JavaScript/Wasm, HTTPS with engine certificate validation, cookies, local storage, navigation, search (DuckDuckGo), page zoom, history/bookmarks, download chooser, find, 32 tab descriptors and at most two live views. Popups use a related view when capacity permits. To open more tabs, unload inactive tabs explicitly via Menu or close a live tab. Reload restores a suspended tab's WebKit back/forward session. DOM state, forms, scroll position and popup/opener state are not guaranteed to survive. No silent destructive eviction. No extensions, sync, password manager, persistent tab restoration, download manager, private mode or Chrome-specific services yet. Media codecs depend on installed GStreamer packages. No guarantees for DRM, WebRTC, WebGL or heavy apps. Default permissions follow WebKit.

E Ink policy: software graphics (hardware acceleration policy NEVER), GTK animations off, no smooth scrolling, media playback requires user gesture, optional reduced-motion CSS, 44px controls, page up/down buttons. Existing Xorg/EPD bridge owns physical updates. No special waveform selection or FPS cap asserted. Page cache disabled, document-browser cache model, soft 128 MB pressure target per web process, not a total or hard memory cap. No process consolidation or sandbox weakening. Peak RAM can still exceed available memory. Keep JIT and standards support enabled. Check RGB565 visual first; use the documented 24-bit visual only if needed.

## Physical acceptance (not yet completed)

Test normal graphical reader session with both orientations, touchscreen, system keyboard, page scrolling, zoom, suspend/resume, reload after web process termination, correct invalid TLS rejection, chooser and downloads, popup authentication, cookies and local storage across restart, and tab unloading/restoration. Check that a third live view is refused without destroying existing state.

Test cold/warm static fixture, Wikipedia, GitHub, MathJax, search and an authenticated site. Compare stock and other engines. Record wall time to first useful page, total PSS across shell and WebKit processes, MemAvailable, swap/zram activity, kernel OOM messages, idle CPU and physical tap-to-visible-frame latency. Run pb626-profile-memory before launch and during each test; use /proc/PID/smaps_rollup for all browser processes, not only shell. Check eMMC space with apt simulation. No hardware qualification markers until measured. If WebKit is too heavy, compare WPE or Chromium before committing to an engine fork.
