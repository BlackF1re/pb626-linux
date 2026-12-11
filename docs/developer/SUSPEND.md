# Suspend and resume

## Policy

Working idle uses ARM WFI, tickless HZ=100, CPUFreq and runtime device PM.
The board has no qualified deeper cpuidle states. s2idle freezes tasks and suspends devices without a SoC power cycle;
deep cuts SoC rails via AXP209 and retains DRAM. Hibernation and hybrid
sleep are disabled. Fresh images bind Power tap to the desktop sleep action and double tap to
poweroff. A visual-only lock is not authentication or suspend.

Earlier images passed s2idle and deep operation on the target reader.
Current-image acceptance is separate; no suspend-qualified marker is required.
Settings and the power key
respect logind inhibitors. Idle-only requests require confirmed discharge and,
by default, no active or unknown non-loopback network link. Direct systemctl
suspend requires a running desktop via pb626-sleep.service; without an explicit
mode request the current implementation selects s2idle.

Raw writes to /sys/power/state bypass the userspace transaction and are
lab-only.

## Transaction

The renderer acknowledges a completed sleep frame and STREAMOFF before systemd
enters kernel PM. No successful ACK means no suspend. Save and turn off
frontlight/LED. Stop-post restores indicators and a fresh frame on wake or
failure; queued wake-key edges are drained.

E Ink uses stream-scoped runtime PM with 5 s idle parking, VCOM/drive/logic off
in that order and preserved settling delays; system PM rejects streaming. ELAN
releases contacts, disables IRQ and power, then resets/handshakes on resume.
LRADC stops conversion and releases cached keys. GPIO, MMC, I2C and USB have
subsystem PM paths, not guaranteed physical recovery.

## Deep contract

Linux saves SoC and CPU state and the first 64 training bytes, commits a
checked AXP209 cache record, then enters SRAM. SPL decides before cold PMIC
setup, validates and consumes the record, requires retained pads and restores
DRAM without destructive sizing. The exact linked cpu_resume address is paired
at build time. Watchdogs bound failures. See [ABI and diagnostic
codes](../../BT0-uncaged/RESUME.md) and [factory evidence](../research/FACTORY-SUSPEND.md).

Previous RTC-based tests rebooted instead of resuming; the replacement has
subsequently passed retained-memory and boot-ID checks ([recorded
trials](https://github.com/BlackF1re/pb626-linux/blob/7eefa96d78750395c9767f418aadee6a46d2a3e5/docs/PB626_QUALIFICATION_HISTORY.md#rtc-wake-2026-11-30)).

## Wi-Fi, USB and wake

Pinned rtl8xxxu lacks USB suspend/resume/autosuspend callbacks and does not
advertise mac80211 PS. USB core may unbind/rebind during sleep. Do not force
radio autosuspend or fake callbacks. Keep MUSB's native PM policy. USB gadget
enumeration after sleep may require reconnect; verify on the actual host. USB
tethering and MTP hold sleep inhibitors.

With a configured graphical lock, normal-boot USB data is detached before the
lock is presented; the configured default is restored after authentication. The
independent lock idle timer requests s2idle (including on external power;
system inhibitors still apply), retries rejected requests after five seconds
and retries an accepted request after the board timeout if the authentication
prompt survives.

It preserves the live frontlight preference on first use and never increases
brightness during dimming. USB VBUS wake is not yet physically qualified in
either sleep mode. Power-key wake uses AXP20x PEK. The external PCF8563 alarm
drives the shared A13 NMI and AXP209 GPIO2. Earlier images passed RTC wake in
freeze, s2idle and deep; the reduced-voltage native image still needs
retesting.

Full power-off RTC wake is not qualified. Use systemd-inhibit for long work.

## Acceptance

With verified full backup and independent Menu/FEL recovery, test
freezer/devices/platform/processors/core PM_DEBUG stages, then restore pm_test
to none. Test genuine deep separately; same boot ID, a retained locked-memory
signature and increased suspend success in that same boot are required. Record
pb626-resume-status, logs, actual current/rails, suspend_stats and
wakeup_sources.

Validate eMMC and filesystems, E Ink/brightness, touch/keys, RTC, USB, Wi-Fi
transfers, charge state, immediate/held-key wake, failure rollback and repeated
cycles under memory pressure. See [hardware
checklist](QUALIFICATION.md). CI cannot certify retention or analog
DRAM training.

## Desktop-owned policy

The active desktop owns inactivity preferences and sleep presentation. It
selects when to suspend, lock, dim, blank or power off; the renderer does not
poll IDLETIME. The board still enforces USB, battery, network and
inhibitor constraints and synchronizes scanout before system suspend. Kaarne
uses its own XDG configuration; old settings remain on disk for manual
migration.

Without a DE policy provider no automatic idle actions occur. No automatic
escalation is advertised. External power gestures and sleep requests use the
session event adapter; without a visual provider the current frame is retained.

Legacy inactivity files are preserved but no longer writable through the old idle-policy/desktop-idle commands. Set timers in the active desktop. The privileged idle-network safeguard still controls whether an idle suspend/shutdown request is permitted.

## Sleep presentation

The idle display stage and both suspend modes use the existing filtered screen
snapshot and sleeping-book symbol. With authentication enabled, only the
filtered snapshot is stored in the private locker work directory before mapping
XSecureLock; it is retained until unlock. Cold startup has no prior session
image. Snapshot failure aborts normal sleep presentation instead of silently
substituting white.

The suspend barrier submits GC16 using the acknowledged panel history rather
than INIT. Boot, explicit refresh and error recovery retain their separate
reset paths. The poweroff-only `pb626-final-frame.service` still initializes
the panel after desktop stop.

## RTC (PCF8563)

The external RTC is rtc0; RTC class, device, sysfs, proc, HCTOSYS and
SYSTOHC are enabled. Keep RTC in UTC. Systemd-timesyncd handles network
synchronization; no periodic raw I2C writer is needed.

```sh
for f in name date time hctosys; do cat "/sys/class/rtc/rtc0/$f"; done
cat /proc/driver/rtc
hwclock --show --utc --rtc /dev/rtc0
timedatectl status
```

After confirming synchronized system time, root may run
`hwclock --systohc --utc --rtc /dev/rtc0`. Validate alarm capability and
pilot wake before unattended runs. See [diagnostics](../../diagnostics/README.md).
