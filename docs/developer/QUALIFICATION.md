# Hardware acceptance

**Target:** late ELAN/eMMC PB626 Plus, A13, 256 MiB. Record the installed
commit, artifact/run, board, test conditions, outcome and private evidence.
Use PASS/FAIL/BLOCKED/NA/RETEST. Previous PASS does not qualify changed
dependencies or another board. Build/model PASS is not HW PASS.

## Release gates

| Area | Required physical checks |
| --- | --- |
| Recovery and installation (P0) | Cold Menu/FEL, RecoveryTest, Preflight, complete same-CID backup, WBF/VCOM; normal boot and repeated FEL after install |
| Basic runtime (P0) | Touch, keys, rescue escape from fullscreen, USB ACM authentication, lock/unlock, shutdown and reboot |
| Desktop | Rotation and touch alignment, panels/struts, settings save/cancel/reset/search, shutter and widgets, OSK/manual and AT-SPI, apps, selection and gestures |
| Network and USB | Wi-Fi association/reconnect, SSH policy and sessions, RDP authentication/idle, ACM/Charge, MTP/SD, tether DHCP/DNS/NAT, HID profiles, unplug and lock/sleep transitions |
| Power (P0) | Battery telemetry, low-battery action, bypass/limit, frontlight, RTC, s2idle/deep, failure rollback, concurrent requests and VBUS wake |
| Storage (P0) | Disposable SD mount/unmount, clean shutdown, file integrity; no root export |
| E Ink and resources | Six waveform modes, optical ghosting and ACK latency; RAM/PSS, CPU wakeups, current and autonomy at matched workload/brightness/temperature |
| Stability (P0) | Overnight soak, MUSB/TPS65185 failure localization, recovery without unsafe resets |

For each run, start with the verified recovery path. Do not flash merely
to repeat an already installed candidate. Never infer a hardware pass
from enumeration or a software test.

## Separate lab gates

- [Suspend](SUSPEND.md): same boot ID, retained RAM signature, eMMC digest,
  RTC/power-key wake and repeated cycles; test on battery and USB.
- [DVFS](../research/DVFS.md): +75 mV qualified in RAM on one chip; +150 mV default is
  not population-qualified. Native battery/deep resume and temperature
  variation remain open. Calibrate in MMC-disabled [Hardware Lab](../../hardware-lab/README.md).
- [Charger-only boot](../user/POWER.md#charger-only-boot), brownout, watchdog/pstore, full restore
  including interruption, DMA release and alternate GPU/SD/board profiles:
  separate controlled tests with owner approval. No automatic fault
  injection, raw PMIC writes or speculative GPIO/rail changes.

## Evidence and open regressions

| Evidence on earlier images | Remaining checks |
| --- | --- |
| Native boot, touch/display, s2idle/deep retained-memory and RTC wake | New DVFS native image, long battery cycles, VBUS wake |
| Windows 11 RNDIS DHCP/DNS/HTTPS and authenticated ACM | Linux hosts, re-association, all USB modes and current image |
| RDP login on firmware #102 with hotfix | Current authentication, session/idle policy, bans, memory |
| UI and HID fixes | R07 intermittent home launch, R18 rotation with right status/bottom navigation/top tabs, R21 VBUS wake, B18 escape/C04 serial recovery; retest fixes |

See [diagnostics](../../diagnostics/README.md), [Windows installation](../user/INSTALL.md)
and [board profile](../research/HARDWARE.md). Do not enable experimental
qualification markers without the matching physical evidence.

## Detailed criteria and earlier evidence

The following immutable Git records preserve every original criterion ID,
method, observation and run reference. Use the detailed procedures when
testing the relevant subsystem; do not treat historical statuses as current.

- [68-scenario operator checklist](https://github.com/BlackF1re/pb626-linux/blob/7eefa96d78750395c9767f418aadee6a46d2a3e5/docs/HARDWARE-CHECKLIST-RU.md)
- [696-criterion inventory and test matrix](https://github.com/BlackF1re/pb626-linux/blob/7eefa96d78750395c9767f418aadee6a46d2a3e5/docs/PB626_FULL_QUALIFICATION.md)
- [Physical results, Nov–Dec](https://github.com/BlackF1re/pb626-linux/blob/7eefa96d78750395c9767f418aadee6a46d2a3e5/docs/PB626_QUALIFICATION_HISTORY.md)
- [UI and hardware findings, Dec 8–9](https://github.com/BlackF1re/pb626-linux/blob/7eefa96d78750395c9767f418aadee6a46d2a3e5/docs/HARDWARE-FINDINGS-2026-12-08.md)

Before merge, require CI and full Firmware success; Hardware Lab if affected.
Review changed package ownership, manifests, paired kernel/SPL and open P0
failures. Log new hardware results with exact provenance, not build-progress diaries.
