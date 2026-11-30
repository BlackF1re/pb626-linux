# Suspend and resume

## Policy

Working idle uses ARM WFI, tickless HZ=100, CPUFreq and runtime device PM.
The board has no qualified deeper cpuidle states. s2idle freezes tasks
and suspends devices without a SoC power cycle; deep
which cuts SoC rails via AXP209 and retains DRAM. Hibernation and hybrid
sleep are disabled. The default short power-key convenience lock is
not authentication or system suspend.

The owner has confirmed s2idle and deep operation on the target reader.
The obsolete suspend-qualified marker is no longer used. Settings and the
power key respect logind inhibitors. Idle-only requests require confirmed
discharge and, by default, no active or unknown non-loopback network link.
Direct systemctl suspend requires a running desktop via pb626-sleep.service;
without an explicit mode request the current implementation selects s2idle. Raw writes to
/sys/power/state bypass the userspace transaction and are lab-only.

## Transaction

The renderer acknowledges a completed sleep frame and STREAMOFF before
systemd enters kernel PM. No successful ACK means no suspend. Save and
turn off frontlight/LED. Stop-post restores indicators and a fresh frame
on wake or failure; queued wake-key edges are drained. E Ink uses
stream-scoped runtime PM with 5 s idle parking, VCOM/drive/logic off in
that order and preserved settling delays; system PM rejects streaming.
ELAN releases contacts, disables IRQ and power, then resets/handshakes
on resume. LRADC stops conversion and releases cached keys. GPIO, MMC,
I2C and USB have subsystem PM paths, not guaranteed physical recovery.

## Deep contract

Linux saves SoC and CPU state and the first 64 training bytes, commits
a checked AXP209 cache record, then enters SRAM. SPL decides before
cold PMIC setup, validates and consumes the record, requires retained
pads and restores DRAM without destructive sizing. The exact linked
cpu_resume address is paired at build time. Watchdogs bound failures.
See [ABI and diagnostic codes](../BT0-uncaged/RESUME.md) and
[factory evidence](FACTORY-SUSPEND.md). Previous RTC-based tests rebooted
instead of resuming; the replacement has subsequently passed retained-memory
and boot-ID checks (see PB626_FULL_QUALIFICATION.md and the owner's acceptance).

## Wi-Fi, USB and wake

Pinned rtl8xxxu lacks USB suspend/resume/autosuspend callbacks and does
not advertise mac80211 PS. USB core may unbind/rebind during sleep.
Do not force radio autosuspend or fake callbacks. Keep MUSB's native PM
policy. USB gadget enumeration after sleep may require reconnect;
verify on the actual host. USB tethering holds a sleep inhibitor.
Power-key wake uses AXP20x PEK; PCF8563 has no proven IRQ wiring, so
RTC alarm wake is not supported. Use systemd-inhibit for long work.

## Acceptance

With verified full backup and independent Menu/FEL recovery, test
freezer/devices/platform/processors/core PM_DEBUG stages, then restore
pm_test to none. Test genuine deep separately; same boot ID, a retained
locked-memory signature and increased suspend success in that same boot
are required. Record pb626-resume-status, logs, actual current/rails,
suspend_stats and wakeup_sources. Validate eMMC and filesystems,
E Ink/brightness, touch/keys, RTC, USB, Wi-Fi transfers, charge state,
immediate/held-key wake, failure rollback and repeated cycles under
memory pressure. See [hardware checklist](HARDWARE-QUALIFICATION.md).
CI cannot certify retention or analog DRAM training.

## Desktop policy handoff

The renderer remains the default inactivity-policy owner during migration.
For a Kaarne build advertising all five inactivity features (idle-suspend-v1,
sleep-mode-v1, idle-dim-v1, idle-blank-v1 and idle-poweroff-v1), the administrator
can explicitly set PB626_IDLE_OWNER=desktop in a systemd drop-in for
pb626-desktop.service ([Service], Environment=PB626_IDLE_OWNER=desktop).
The handoff is refused if the saved legacy policy requires RTC continuation
(two enabled sleep stages or shutdown after sleep), is malformed, or the
shell lacks any feature. The session passes the handoff to the renderer and
Kaarne; the renderer then does not execute its legacy inactivity stages.
The Kaarne timeouts must be configured explicitly; old preferences are not
overwritten or silently converted. This remains an experimental handoff:
test the interaction between blank input grabs, hardware power gestures and
external system suspend before using it on a physical reader. Normal sleep IPC, hardware power-key
handling, battery protection, USB checks and logind inhibitors remain.
No daemon is installed. Matchbox retains the native policy.
