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

The full neutral template is generated in each DMA buffer at allocation;
only two 256-word row patterns are retained for sparse updates. Host tests
compare those patterns with every row of the original scan template.
This saves about 0.89 MiB of always-touched worker storage versus the
original template, not DMA. Template generation does not alter PIN32
timing, voltage, waveform, grayscale, protocol, queue or visual depth.

Each X client is retried independently with backoff; X server or managed renderer failure restarts the desktop. USB login remains independent. Measure PSS, MemAvailable, CMA, zram and PSI with pb626-diagnostics --memory.

## Debian renderer resource isolation

The desktop service and the transient renderer scope are sibling units in
pb626.slice. systemd-run --scope (Debian systemd 257) retains the launcher
environment and execs the bridge in place; its child worker inherits the same
cgroup. BindsTo and After tie the scope lifetime to the desktop. The scope has
CPUWeight=200 (desktop default 100), MemoryLow=16M, OOMPolicy=stop and a
bounded stop timeout.

The parent slice has the same MemoryLow allocation so the soft reclaim
preference propagates. This is not a 16 MiB reservation, a guarantee against
OOM, or a hard limit on browsers. No system-wide OOM daemon is added.
OOMScoreAdjust and nice preference are retained only for the renderer.

Verify the scope exists and contains only bridge/worker processes;
record memory.current, memory.low, memory.events, pressure and CPU
weight with pb626-diagnostics --memory while compiling, browsing, sleeping
and restarting. Confirm the old scope disappears before a new owner
acquires the panel. For diagnostic recovery, set PB626_RESOURCE_SCOPE=0
in the desktop service environment and restart; this restores the
previous same-service behavior.

## Device-driven desktop lifetime

Debian's desktop binds to dev-video0.device and orders after it. A udev rule
tags video0 for systemd and requests the desktop when it appears, including
delayed registration. The device job is bounded at 30 s: missing E Ink must not
block the independent USB rescue console forever. The worker still verifies the
sun5i-eink driver and format before output.

PID 1 creates/removes the existing runtime directory; no Debian loop polls for
video0 or manually deletes the service-owned directory. Manual startup retains
a bounded wait. ELAN readiness uses the weak dev-input-pb626_touch.device
dependency and a 5-second job timeout instead of a repeated sysfs scan in
Debian. Absence permits the existing pointer fallback. Manual startup keeps
bounded discovery. Dynamic touch hotplug is not implemented.

The Debian rootfs builder runs its own systemd-analyze verify and udevadm
verify on installed units/rules before emitting an image.

## Critical battery confirmation

The ordinary 60-second fallback timer and power_supply uevents remain. A first
confirmed critical reading arms a nonpersistent one-shot systemd timer for 12
seconds, not a continuously faster polling loop. A second reading at least 10
seconds later and a final charger recheck are required before requesting normal
poweroff. Missing charger-online telemetry, contradictory supply state or a
recovered capacity clear the confirmation.

This intentionally fails closed on unverified telemetry; validate AXP209 status
and shutdown margin on the actual battery. Host tests use fake sysfs, uptime
and a fake systemctl, never the host power manager.

## Physical acceptance and experimental limits

The [renderer reference](EINK.md#current-renderer) defines the shipped
RGB565, capture-strip, packed-level and NEON implementation. Depth 24 is
an override. Packed transitions, smaller DMA queues, idle DMA release and
shared framebuffer remain separate experiments. Compare optical output,
latency and resource use; do not add theoretical savings as measured RAM.

- Test interrupted refresh, service restart, USB login, delayed input,
  missing WBF and temperature failures. Dynamic touch hotplug is unsupported.
- Measure tmpfs, reclaim preference and Wi-Fi runtime PM under real workloads;
  avoid arbitrary hard limits, disabling OOM or unqualified module unloading.
- Retest suspend, critical battery shutdown and charger-only boot as specified
  in [hardware acceptance](QUALIFICATION.md). In-place updates and crash-log
  retention are not qualified. Keep the last verified rescue image.

## Optional idle DMA queue reclamation

The worker supports a RELEASE_QUEUE command after STREAMOFF, unmaps all buffers
and issues VIDIOC_REQBUFS(count=0). The worker remains the sole owner of the
video device and retains the acknowledged packed panel history. The next update
lazily allocates the ordinary full queue and rebuilds neutral templates; no
INIT or waveform change is introduced solely by freeing buffers.

Potential reclaim is about 7.1 MiB of DMA/CMA, not an increase in physical RAM.
The bridge can release after 30 seconds of settled inactivity or before
acknowledged suspend, using its existing deadline loop. No extra timer is armed
when disabled.

This is opt-in only: create /etc/pb626/dma-release-qualified as root after
testing reallocation, repeated idle/wake cycles and severe memory pressure on
the physical board, then restart the desktop. Remove the marker to restore the
known persistent-queue behavior. Do not qualify the experiment on QEMU alone.
Record CmaFree, MemAvailable and refresh latency before/after; a failing ioctl
follows existing worker recovery.

See [hardware acceptance](QUALIFICATION.md) and [diagnostics](../../diagnostics/README.md)
for recovery requirements and measurement procedures.

## Queue and transition qualification

The default remains eight PIN32 buffers, unpacked transitions and persistent
DMA. Root may set one option at a time in /var/lib/pb626/desktop.conf and
restart pb626-desktop.service: PB626_EPD_QUEUE=6 (or 4),
PB626_EPD_PACKED=1, PB626_EPD_DMA_TRACE=1. The packed worker is built and
ARM-tested with the same release flags, installed privately and not resident
unless selected. Charger UI and the wire protocol are unchanged. Prefill
must not exceed the requested queue size. Remove the overrides to revert.

Trace is independent of PB626_EPD_PROFILE. It records requested/actual buffer
count, mapped bytes, allocation/release durations, the first ACK following
release, and the idle decision at 30 s; blockers is a bitmask: 1 no frame, 2
dirty, 4 pending, 8 cleanup, 16 lock, 32 no XDamage. Zero permits release.

Only with trace enabled can a blocked idle deadline cause one diagnostic wake;
there is no extra periodic polling. Compare with/without general profiling;
keep the idle-release marker opt-in.

Use at least ten idle/wake cycles (including clock minute boundaries), full
grayscale, mixed waveforms, rapid page turns, suspend/resume and reallocation
under measured memory pressure. Match temperature, WBF, VCOM, application
content and workload. Record the monotonic journal, CmaFree, MemAvailable, PSS,
zram/PSI and kernel OOM/compaction counters. Compare first ACK and scan gap
distributions plus physical ghosting.

Six/four buffers save 1.78125/3.5625 MiB of DMA on 4 KiB pages; packed
transitions save 663.25 KiB of storage (not a PSS measurement). Do not qualify
smaller queues or packed transitions on QEMU timing.

## SSH socket and capture strips

The normal firmware uses ssh.socket, ordered after normal boot selection and
the per-network SSH guard. The image removes obsolete early activation links
before enabling the socket. A complete local unit in /etc/systemd/system
replaces the vendor's explicit early Before=sockets.target edge, which cannot
be removed with a drop-in.

The installed ARM systemd graph passed in [run 47890372262](https://github.com/BlackF1re/pb626-linux/actions/runs/47890372262), including boot, suspend
and shutdown targets; this is not a physical boot test. Verify cold boot with
global SSH enabled on both allowed and forbidden networks, login/SFTP and
reconnect, fresh host keys, charger-only boot and graphics failure. Use an
independent serial USB console for changes to SSH activation. Standard
authentication is unchanged.

PB626_EPD_CAPTURE_ROWS=32/64/128/256 selects the capture strip size at desktop
start (default 128). The host tests compare full/partial pixel results with an
exact reference at both depths. For 64/32 rows the allocated segment capacity
is smaller by 128/192 KiB at 16-bit (256/384 KiB at 24-bit), while the portrait
capture touches roughly 95/143 KiB fewer pixel bytes.

These are capacity/traffic calculations, not PSS measurements; more round trips
may increase CPU/latency, so measure separately. Trace also records update ACKs
after gaps of at least one second to identify clock/status updates that restart
the 30-second idle countdown.

The packed hot loop combines high-bit masks with low-byte pin lookups
instead of reconstructing four 16-bit transitions for each group and phase.
Tests exhaust all 16 masks in both halves of the packed bitmap. In the amd64
CPU-only audit, dense varied input with indexed-to-generic fallback was 221801
ns packed versus 216230 ns unpacked (medians of five runs).

ARMhf QEMU tests verify correctness, not latency. Actual scan timing and power
still require the physical device; keep the packed worker opt-in. See
[performance experiments](../research/PERFORMANCE.md) for the reproducible benchmark.

## Crash-log retention gate

The board description declares 256 MiB of DDR3 at 0x40000000 and a reusable 32
MiB CMA pool. Neither defines a proven persistent crash-log reservation. The
existing retained-DRAM resume path deliberately avoids destructive DDR
initialization and restores the first 64 training bytes; it is not the
cold/watchdog boot path.

A Linux reserved-memory node alone cannot protect contents from SPL/ROM memory
initialization or image loading before Linux. Leave ramoops disabled until a
proposed range is checked against the actual boot chain, loaded image ranges
and CMA, and a controlled physical retention test demonstrates survival across
the relevant reset. Do not induce a panic/reset on the owner's device without
separate authorization.

The existing persistent journal, opt-in soak and independent rescue path remain
available in the meantime. This is a deferred hardware feasibility gate, not a
claim that pstore is impossible or implemented.
