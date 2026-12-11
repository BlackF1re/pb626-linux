# PB626 diagnostics

Use one command on the native reader: **pb626-diagnostics**. The
standalone diagnostics artifact also includes the clock and helper files;
copy the complete directory and verify SHA256SUMS. No resident daemon.

## Read-only reports

| Command | Output |
| --- | --- |
| `pb626-diagnostics --probe` | Allowlisted hardware inventory; no MAC, CID or kernel log. Review before sharing. |
| `pb626-diagnostics --inspect` | Minimal Linux rescue inventory; kernel logs may identify the device. Keep private. |
| `sudo pb626-diagnostics --memory` | PSS, reclaim, cgroups, pressure, idle and power |
| `pb626-diagnostics --power` | Supply, CPU frequency/idle, runtime PM and suspend counters |
| `sudo pb626-diagnostics --output baseline.txt --interval 60` | Full report, two snapshots and one-minute battery samples |

The probe and inspect implementations can also run standalone from source
(`diagnostics/probe-device.sh`, `diagnostics/inspect-live.sh`) on stock/minimal Linux.
The full report may include private logs and network details. Output files
are private and never overwritten. Review all reports before sharing.

## Active diagnostics

Use USB ACM for tests that can stop the desktop or disconnect SSH.

| Option | Test |
| --- | --- |
| `--bench` | 32 MiB SHA-256, bounded RAM copy/fill and direct MMC reads (no writes) |
| `--input /dev/input/event0 20` | Operator input sample; exercise only test keys |
| `--ping HOST` | Network latency |
| `--panel 3` | Six E Ink modes, root and stopped desktop; calibrated WBF required |
| `--suspend`, `--trace-suspend` | s2idle/manual wake, pm_test none; optional isolated kernel trace |

Panel scans measure controller ACK, not optical response. Timer resolution
is not measurement accuracy. See [E Ink](../docs/developer/EINK.md) and
[hardware acceptance](../docs/developer/QUALIFICATION.md).

## Overnight observation

```sh
sudo systemd-run --unit=pb626-soak --property=RuntimeMaxSec=13h \
  /usr/sbin/pb626-diagnostics --soak 720
```

Logs: `/var/lib/pb626/diagnostics`. Each sample has boot ID, uptime,
watchdog, services, device, memory, IRQ, tasks and journal stage markers.
Failed probes are logged; sampling continues. No watchdog is armed and
sleep is not prevented. Stop with `sudo systemctl stop pb626-soak`.

After failure, preserve the log and `journalctl -b -1 -k`. Missing end
markers only bound observable progress; timeout cannot interrupt all
kernel D-state I/O. Hard power loss may lose buffered markers. Do not
enable an unqualified hardware watchdog or assume pstore retention.

## Suspend qualification

Separate from ordinary diagnostics. Use verified backup and cold FEL
recovery; first run the capability check and one pilot wake. See
[Suspend](../docs/developer/SUSPEND.md). The Python helper checks retained RAM,
read-only eMMC digest, boot ID, RTC alarm and kernel counters.

```sh
sudo pb626-diagnostics --qualify-suspend check
sudo systemd-run --property=LimitMEMLOCK=64M --unit=pb626-suspend-test \
  /usr/sbin/pb626-diagnostics --qualify-suspend run --mode s2idle --cycles 1
```

Report: `/var/lib/pb626/suspend-test/report.json`. Archive before a new
run. Recover interrupted tests with `--qualify-suspend recover`; the
boot recovery unit calls the same command. Hardware tests are not
automatic release qualification.
