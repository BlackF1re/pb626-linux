# Native reliability and memory policy

The scanout worker uses bounded command/ACK deadlines (45 s from send,
including overlapped INIT), and bounded reap with EOF, TERM and KILL. If the
worker cannot be reaped, do not create a replacement; the inherited bridge lock
and the video device flock prevent concurrent panel owners. Recover from a
failed operation with RESET, which uses factory INIT before the next full
frame.

A stuck kernel ioctl requires operator recovery; no automatic power cycling or
unsafe reset. The ready marker is removed on update failure. Temporary sensor
read failures are retried before driving the panel. An out-of-range temperature
still prevents output. Indexed allocation failure falls back to staged
rendering without reducing the queue.

Each DMA buffer generates its neutral template at allocation. Two 256-word row
patterns support sparse updates, saving about 0.89 MiB of always-touched worker
storage. Host tests compare every template row. PIN32 timing, voltage, protocol, waveform, queue
and visual depth are preserved.

Each X client is retried independently with backoff; X server or managed renderer failure restarts the desktop. USB login remains independent. Measure PSS, MemAvailable, CMA, zram and PSI with pb626-diagnostics --memory.

## Debian renderer resource isolation

The desktop service and the transient renderer scope are sibling units in
pb626.slice. systemd-run --scope (Debian systemd 257) retains the launcher
environment and execs the bridge in place; its child worker inherits the same
cgroup. BindsTo and After tie the scope lifetime to the desktop. The scope has
CPUWeight=200 (desktop default 100), MemoryLow=16M, OOMPolicy=stop and a
bounded stop timeout.

The parent slice propagates the 16 MiB soft reclaim preference. **Note:** MemoryLow
provides best-effort reclaim protection without reserving RAM. Renderer OOMScoreAdjust and nice apply only to its scope.

Verify the scope exists and contains only bridge/worker processes;
record memory.current, memory.low, memory.events, pressure and CPU
weight with pb626-diagnostics --memory while compiling, browsing, sleeping
and restarting. Confirm the old scope disappears before a new owner
acquires the panel. For diagnostic recovery, set PB626_RESOURCE_SCOPE=0
in the desktop service environment and restart; this restores the
previous same-service behavior.

## Device-driven desktop lifetime

The desktop binds to dev-video0.device; udev tags and requests it on registration.
A 30 s device timeout preserves independent USB rescue. The worker verifies sun5i-eink driver
and format. PID 1 owns the runtime directory. ELAN uses a weak device dependency
with a 5 s timeout; absence enables pointer fallback. Manual startup uses bounded
discovery. Dynamic touch hotplug is unsupported.

The Debian rootfs builder runs its own systemd-analyze verify and udevadm
verify on installed units/rules before emitting an image.

## Critical battery confirmation

A critical reading arms a nonpersistent 12 s one-shot timer alongside the 60 s
fallback and power_supply events. Poweroff requires a second critical reading
at least 10 s later and a final charger recheck. Missing/contradictory charger
telemetry or recovered capacity clears confirmation. Validate AXP209 status
and shutdown margin on the battery.

## Physical acceptance and experimental limits

See [renderer reference](EINK.md#current-renderer) for shipped settings.
Test interrupted refresh, service restart, USB login, delayed input, missing WBF,
temperature failures, reclaim and Wi-Fi runtime PM under real workloads. Retest
suspend, low battery and charger-only boot per [hardware acceptance](QUALIFICATION.md).
In-place updates and crash-log retention await qualification. Keep verified rescue.

## Optional idle DMA queue reclamation

RELEASE_QUEUE after STREAMOFF unmaps buffers and calls VIDIOC_REQBUFS(count=0).
The worker keeps sole device ownership and acknowledged packed panel history. The next update
allocates the full queue and neutral templates, preserving waveform and INIT policy.
Potential DMA/CMA reclaim: about 7.1 MiB. The bridge releases after 30 s of settled
inactivity or before acknowledged suspend using its deadline loop.

After physical reallocation, idle/wake and memory-pressure tests, enable as root
with /etc/pb626/dma-release-qualified and restart desktop. Remove the marker to revert.
Record CmaFree, MemAvailable and refresh latency before/after; a failing ioctl
follows existing worker recovery.

See [hardware acceptance](QUALIFICATION.md) and [diagnostics](../../diagnostics/README.md)
for recovery requirements and measurement procedures.

## Queue and transition qualification

The default remains eight PIN32 buffers, unpacked transitions and persistent
DMA. Root may set one option at a time in /var/lib/pb626/desktop.conf and
restart pb626-desktop.service: PB626_EPD_QUEUE=6 (or 4),
PB626_EPD_PACKED=1, PB626_EPD_DMA_TRACE=1. The packed worker loads on selection.
Charger UI and wire protocol are unchanged. Prefill is bounded by the requested
queue size. Remove overrides to revert.

Trace is independent of PB626_EPD_PROFILE. It records requested/actual buffer
count, mapped bytes, allocation/release durations, the first ACK following
release, and the idle decision at 30 s; blockers is a bitmask: 1 no frame, 2
dirty, 4 pending, 8 cleanup, 16 lock, 32 no XDamage. Zero permits release.

Trace permits one diagnostic wake at a blocked idle deadline. Compare with/without
profiling; idle release remains opt-in.

Use at least ten idle/wake cycles (including clock minute boundaries), full
grayscale, mixed waveforms, rapid page turns, suspend/resume and reallocation
under measured memory pressure. Match temperature, WBF, VCOM, application
content and workload. Record the monotonic journal, CmaFree, MemAvailable, PSS,
zram/PSI and kernel OOM/compaction counters. Compare first ACK and scan gap
distributions plus physical ghosting.

Six/four buffers save 1.78125/3.5625 MiB of DMA on 4 KiB pages. Packed transitions
reduce storage by 663.25 KiB; measure PSS and queue latency on-device.

## SSH socket and capture strips

The normal firmware uses ssh.socket, ordered after normal boot selection and
the per-network SSH guard. The image removes obsolete early activation links
before enabling the socket. A complete local unit in /etc/systemd/system
replaces the vendor's explicit early Before=sockets.target edge, which cannot
be removed with a drop-in.

The ARM systemd graph passed [run 47890372262](https://github.com/BlackF1re/pb626-linux/actions/runs/47890372262).
Verify cold boot on allowed/forbidden networks, login/SFTP, reconnect, new host
keys, charger-only boot and graphics failure. Use USB ACM for SSH activation changes.

PB626_EPD_CAPTURE_ROWS=32/64/128/256 selects the capture strip size at desktop
start (default 128). The host tests compare full/partial pixel results with an
exact reference at both depths. For 64/32 rows the allocated segment capacity
is smaller by 128/192 KiB at 16-bit (256/384 KiB at 24-bit), while the portrait
capture touches roughly 95/143 KiB fewer pixel bytes.

Measure PSS, CPU and latency separately; more capture round trips may increase
CPU use. Trace records ACKs after gaps ≥1 s to identify updates that restart idle countdown.
The packed loop combines high-bit masks and low-byte pin lookups. Tests exhaust
all 16 masks in both bitmap halves. Dense varied amd64 input with indexed-to-generic
fallback: 221801 ns packed, 216230 ns unpacked (five-run medians).

See [performance experiments](../research/PERFORMANCE.md) for benchmarks.

## Crash-log retention gate

The board has 256 MiB DDR3 at 0x40000000 and a reusable 32 MiB CMA pool.
Cold/watchdog boot may overwrite RAM; retained resume preserves it and restores
64 training bytes. Keep ramoops disabled until a candidate range is checked
against SPL/ROM initialization, image ranges and CMA, and physical retention
across reset is verified. Obtain owner approval before inducing a panic/reset.
Until then, use persistent journal, soak and independent recovery.

## Idle memory qualification

Target: 40–50 MiB unavailable (MemTotal minus MemAvailable) after normal boot
with the graphical shell running. Capture `pb626-diagnostics --memory` via USB ACM
at 60 and 180 seconds, with Wi-Fi disabled and enabled.
Compare PSS, anonymous pages, unreclaimable slab, page tables, CMA, zram and services.
**Note:** PSS overlaps unavailable memory; subtracting it would double-count. This revision has no target measurement.
Keep CMA and scanout allocations until restart, suspend and pressure tests pass.

The persistent journal is bounded (8 MiB disk / 4 MiB runtime).
Zram: 128 MiB logical, LZ4, priority 100; /tmp on eMMC.

## External SD storage

Native MMC0 is limited to 12.5 MHz with 1.8 V/SDIO/MMC probing disabled.
The SD service stops after desktop and MTP. Eject flushes the filesystem and
requires successful unmount; physical removal of a mounted card permits lazy detach.
Compare kernel and SD-unit logs for shutdown, reboot, eject and hot removal.
