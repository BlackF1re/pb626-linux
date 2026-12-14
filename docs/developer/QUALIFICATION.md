# Hardware acceptance

**Target:** late ELAN/eMMC PB626 Plus, A13, 256 MiB. Record installed commit,
artifact/run, board, test conditions, outcome and private evidence. Use
PASS/FAIL/BLOCKED/NA/RETEST; retest changed dependencies and boards.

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

Start each run with verified recovery. Reuse the installed candidate when possible.

## Separate lab gates

- The selected 500 mA ceiling is an owner-requested change from the
  original 300 mA and is not physically qualified. Before using the higher
  rate, establish the installed cell manufacturer's limits and verify
  input power, board thermal limits and battery temperature protection.
  Confirm safe operation in normal, sleep, early RAM charge and off
  states. Do not use capacity estimates as proof of charge safety.

- [Suspend](SUSPEND.md): same boot ID, retained RAM signature, eMMC digest,
  RTC/power-key wake and repeated cycles; test on battery and USB.
- [DVFS](../research/DVFS.md): +75 mV qualified in RAM on one chip; +150 mV default is
  not population-qualified. Native battery/deep resume and temperature
  variation remain open. Calibrate in MMC-disabled [Hardware Lab](../../hardware-lab/README.md).
- [Charger-only boot](POWER.md#charger-only-boot), brownout, watchdog/pstore, full restore
  including interruption, DMA release and alternate GPU/SD/board profiles:
  separate controlled tests with owner approval. Avoid automatic fault injection, raw PMIC writes and unverified GPIO/rail changes.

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

Immutable Git records preserve the original criterion IDs, methods, observations
and run references:

- [68-scenario operator checklist](https://github.com/BlackF1re/pb626-linux/blob/7eefa96d78750395c9767f418aadee6a46d2a3e5/docs/HARDWARE-CHECKLIST-RU.md)
- [696-criterion inventory and test matrix](https://github.com/BlackF1re/pb626-linux/blob/7eefa96d78750395c9767f418aadee6a46d2a3e5/docs/PB626_FULL_QUALIFICATION.md)
- [Physical results, Nov–Dec](https://github.com/BlackF1re/pb626-linux/blob/7eefa96d78750395c9767f418aadee6a46d2a3e5/docs/PB626_QUALIFICATION_HISTORY.md)
- [UI and hardware findings, Dec 8–9](https://github.com/BlackF1re/pb626-linux/blob/7eefa96d78750395c9767f418aadee6a46d2a3e5/docs/HARDWARE-FINDINGS-2026-12-08.md)

Before merge, require CI and Firmware success; Hardware Lab if affected.
Review package ownership, manifests, kernel/SPL pairing and open P0 failures.
Record hardware results with exact provenance.
