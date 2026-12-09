# Experimental Kaarne Web device qualification

Not installed in the default image. The existing DE and EPD worker remain
authoritative. Do not enable a browser qualification marker based on CI.
Use a backed-up book with normal USB ACM recovery and the normal desktop.

## Install and launch manually

Use the ARMhf Cortex-A8 Debian artifact from a reviewed Kaarne Web commit
(see BlackF1re/kaarne-web PR #5), verify its SHA256SUMS and BUILDINFO,
and inspect the package architecture and dependencies. Copy the .deb to
the book and install with APT, not dpkg --force. Keep Debian security
updates available. Never install the sid experimental engine in trixie.
The current custom ARMv7 WebKit build has not passed Wasm qualification.

Copy scripts/qualify-browser.sh to the book and run it as root through
authenticated USB ACM. Close any unscoped browser beforehand. The script
uses the existing X11 and desktop D-Bus session, drops privileges to reader
and runs in a transient pb626-browser.scope. It adds no doas permission,
daemon, package pin, autostart, or root GUI process. Do not launch the
desktop icon during this experiment: that path is not scoped yet.

The provisional MemoryHigh=120 MiB, MemoryMax=150 MiB,
MemorySwapMax=32 MiB and CPUWeight=50 are experiment settings, not a
guarantee of adequate RAM or desktop responsiveness. Record baseline
MemAvailable first. A killed browser is a failed workload, even if the
desktop survives. The operator can stop just the browser scope with
systemctl stop pb626-browser.scope from a second authenticated console.

## Record

- Image revision, browser commit, installed WebKit/JavaScriptCore versions,
  kernel, orientation, waveform, DPI, governor and Wi-Fi state.
- pb626-profile-memory before launch, blank, simple page, image-rich page,
  JS workload, after closing tabs, after exiting; collect PSI, zram and
  /sys/fs/cgroup/system.slice/pb626-browser.scope/memory.{current,peak,events}
  while the scope exists. Check cgroup membership of the browser, WebProcess
  and NetworkProcess, and that Xorg, DE and EPD are outside it.
- Check sandbox without disabling it, HTTPS/clock, cookie and storage
  persistence, private tab isolation, downloads, popup sign-in, text
  selection, HTML keyboard focus, rotation, fullscreen and Home/Menu/Power.
- Exercise page switches and forced WebProcess loss using local fixtures;
  retry must be explicit. Check that the desktop stays usable throughout.
- Compare Wi-Fi reconnect and 30 sleep/resume cycles; record failures,
  rendering delays, stale frames and idle power. No physical qualification
  is claimed by this document.
- Revert by closing the scope and removing the optional package with APT;
  retain the browser profile unless the owner explicitly deletes it.

The DE currently identifies Kaarne applications by a WM_CLASS/title prefix.
Capture xprop WM_CLASS and test actual touch ownership on the browser;
do not globally change the DE gesture policy until a specific conflict
is reproduced. Test keyboard-reduced work areas and both orientations.
Use the existing XDamage/EPD update path; no browser driver or waveform
changes. Normal firmware CI remains unchanged.

## Opt-in full image integration

The rootfs builder also accepts PB626_BROWSER_DEB (local reviewed armhf
package), PB626_BROWSER_SHA256 (expected SHA-256) and
PB626_BROWSER_REVISION (40-character source commit). All three are
required together for the opt-in image; normal builds are unchanged.
Use the browser commit that supports --remote-only (f5fea6d9f07cecf3e1bf23b5bf630a6a7d868257
or a reviewed descendant). The builder checks package identity, ABI,
self-test and engine version, and records the package and revision in
output checksums. The revision is operator-supplied provenance, not a
cryptographic attestation from the package builder.

The optional Desktop Entry launches a transient system service with the
same limits as the manual scope. Only the fixed zero-argument helper is
permitted via doas; the application, URL, and forwarded D-Bus command
execute as reader. The service stops with the desktop. The browser
remote-only flag prevents a race from launching an unscoped process.
The helper rejects an existing unscoped browser. It is intentionally
not a general application launcher. The browser has a stable WM_CLASS;
the DE passes its native GTK/WebKit touch events through instead of
classifying it as the shell. Actual touch/keyboard behavior still needs
physical acceptance. The manual root-console scope remains available
when using an installed package outside the opt-in image. Never use the
manual scope and managed service simultaneously.

The existing Firmware workflow now accepts an optional browser_revision
input. It fetches exactly that reviewed public Kaarne Web commit, builds
its Cortex-A8 package against Debian trixie, verifies checksums and passes
the immutable package to the normal image builder. The ordinary image
cache is bypassed for this input; the package/revision remain in final
SHA256SUMS. Empty input keeps normal firmware behavior. This is a software
candidate build, not permission to flash or qualify it as hardware-ready.
