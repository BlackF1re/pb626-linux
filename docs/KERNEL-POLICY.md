# PB626 ELAN/eMMC kernel policy

The target is a 256 MiB single-core A13 Linux computer, not a generic A13
development board. The pinned Megi baseline is resolved through explicit
enable/module/disable requests in scripts/configure-megi-kernel.sh and
checked after olddefconfig, including when restoring a cached kernel.
Unknown or disabled options may disappear from the resolved Kconfig; the
negative checks reject both y and m. This is a shared kernel for native
Debian and RAM recovery; the board DTB controls hardware binding.
SUN5I_PM and ARM_CPU_SUSPEND are required; the paired installer includes
resume-capable BT0. Physical acceptance is documented separately; system suspend no longer uses a qualification marker.

## Hardware

- Keep the E Ink V4L2 driver, TPS65185, CMA, VB2, MBUS DMA, panel GPIOs,
  backlight, ELAN and power/thermal/RTC support built-in. No change to
  waveform, VCOM, panel drive, queue size, pin timings or charger logic.
  Future charger-only UI can use the built-in panel; recovery deliberately
  leaves it unbound, with the established PB4 off hog.
- Keep the internal EHCI/OHCI host and rtl8xxxu for Wi-Fi. External MUSB is gadget-only, with configfs ACM and opt-in RNDIS; RAM recovery also uses NCM. No mass storage. Recovery disables the internal host and I2C2, not the shared
  PHY or SRAM. No legacy touchscreen probes.
- Disable inherited video decoder, conventional display engine and SPI2
  in all normal DTBs. The possible NOR is unconfirmed on this eMMC unit;
  MTD, SPI NOR and the SPI controller are diagnostic modules, with no
  automatic probe. A separate diagnostic DTB can opt in if read-only
  hardware inventory justifies it. No regulator GPIO/polarity changes.
- Keep Mali active in native/RAM DTBs and DRM/Lima as modules; native
  autoload remains blacklisted, and explicit modprobe lima can test it.
  No standard sun4i DRM KMS, legacy framebuffer or fbcon; keep VT for Xorg.

## Multimedia and inherited defaults

The resolved kernel from artifact 15105283721 (before this change) had
DVB_CORE built in, 115 DVB frontend modules, 38 tuner modules and one DVB
SPI module, totaling 2,653,016 bytes of module files. EXPERT changes the
default of MEDIA_SUPPORT_FILTER. Enable that filter explicitly and retain
platform V4L2, the E Ink output driver and its DMA-contiguous VB2 backend.
Disable camera, analog/digital TV, radio, SDR, media test and automatic
ancillary driver selection. Reject any resolved DVB/tuner modules. No
change to display timings or the DMA queue. Module storage savings are
not equivalent to resident RAM savings; compare the newly built zImage
and the running device before claiming a RAM reduction.

## Memory and scheduling

The upstream default CMA DT pool was 96 MiB even though the kernel
fallback was 32 MiB. Both are now 32 MiB; the pool remains reusable and
within the lower 256 MiB. Do not shrink the eight V4L2 scanout buffers.
Measure CmaTotal/CmaFree and test repeated allocations under memory
pressure with and without Lima before reducing further.

EXPERT exposes BASE_SMALL (smaller core structures) and -Os (smaller
kernel code). Preserve the ordinary SLUB allocator: SLUB_TINY is
explicitly intended for <=16 MiB systems, sacrifices debugging and does
not suit this target. Stack protector strong, standard syscall/IPC,
namespaces, seccomp and module loading remain. Enable MGLRU for memory
reclaim and PSI for measurements; the LRU implementation can be compared
at runtime through /sys/kernel/mm/lru_gen/enabled. Keep debugfs and
existing memory/power/Wi-Fi debugging while the port is under development.
Keep memory, PIDs, fair CPU and block IO cgroup controllers; no eBPF
syscall/attachment, legacy device controller, RT group scheduling or
autogroup. Classic socket filters and normal networking are unaffected.
Native cgroup v2 limits can be applied separately; kernel support alone
does not create application memory limits.

Use HZ=100, NO_HZ_IDLE and high-resolution timers. Verify touch,
USB ACM and E Ink latency/refresh stability. Keep cpufreq/cpuidle,
thermal protection and suspend support. Native zram is 128 MiB logical,
LZ4, no backing disk, per-entry tracking (including access timestamps), recompression or zswap. The
size is not preallocated; observe mm_stat and swap pressure rather than
assuming a fixed compression ratio. Existing swappiness=100 is retained
until measured.

## Network and storage

Stateful nftables with inet/IPv4/IPv6, NAT and common rules remains
modular. Remove legacy IP sets/xtables, protocol-specific conntrack/NAT
helpers, flow offload, multipath TCP and unused nft queue/OSF/forwarding
extensions. Keep WireGuard, TUN (OpenVPN), IPsec ESP/XFRM and IPv4/IPv6
policy routing for VPNs, on demand; no VPN or firewall rules are
automatically enabled by this change. Native optional USB sharing uses the normal nftables NAT/filter primitives. No SCSI/USB storage, F2FS,
NBD, CUSE, autofs or unused sensors. Keep ext4 built-in and VFAT, loop,
FUSE as modules. The old SD and recovery eMMC safety conditions remain.

## Qualification

Compare the paired artifacts to the last known-good kernel:
- resolved config, zImage/module sizes, DTB CMA/status and module ABI;
- native desktop, authenticated USB console and read-only FEL rescue;
- eight-buffer E Ink restart under memory pressure, frontlight and touch;
- Wi-Fi reconnect, IPv4/IPv6, nft inet rules and the chosen VPN;
- Lima explicit load/unload, memory pressure, thermal/charging telemetry;
- idle power and timer IRQ rate, zram mm_stat, /proc/pressure, meminfo,
  slabinfo and loaded modules after the same workload.

The firmware build checks policy, not physical hardware. Keep the last
verified recovery and native images until these checks pass.

## Debian 13 userspace compatibility

The native Debian candidate uses systemd and iwd. Keep FHANDLE, POSIX_TIMERS,
KCMP, TMPFS_XATTR, TMPFS/EXT4 POSIX ACLs and AUTOFS_FS for standard systemd
interfaces. The legacy UEVENT_HELPER_PATH is empty, firmware user-helper
fallback is disabled, and the independent FEL recovery remains supported.
Explicit keys, AF_ALG hash/skcipher, AES, ECB/CBC, HMAC/CMAC, MD5/SHA1/SHA2,
RSA and X.509/PKCS8 support cover the iwd kernel crypto contract. This is
not a reason to enable broad BPF or unrelated board drivers. See [native system](NATIVE-SYSTEM.md) and [qualification](HARDWARE-QUALIFICATION.md).

## Cortex-A8 compiler qualification

The pinned kernel implements ARMv8 AES and PMULL acceleration behind CPU
feature checks. The A13 Cortex-A8 cannot register those providers.
Disable CRYPTO_AES_ARM_CE and CRYPTO_GHASH_ARM_CE explicitly; retain
generic AES and the ARM bit-sliced NEON provider. This does not remove
an algorithm available on this hardware.

The resolved configuration in full qualification run 46084101571 confirmed
that SMP and KALLSYMS_ALL were already disabled; Thumb-2, dead-code/data
elimination and Cortex-A8-specific tuning require separate experiments.
The explicit branch qualification workflow builds the production baseline
and each candidate in independent trees, reports vmlinux and compressed
kernel sizes, and verifies the kernel policy after resolving Kconfig.
Candidate builds never populate production caches or enter the flash kit.
Dead-code/data elimination is explicitly experimental in upstream Kconfig;
do not enable it or Thumb-2 until the actual boot/recovery contract and
driver behavior are tested. Keep taskstats, Wi-Fi debugfs, wakelock ABI,
module version checks and other diagnostic/compatibility facilities;
removing an available interface solely to reduce code size does not meet
the functional compatibility requirement.

### Kernel compiler experiment results

Full qualification run [46124456613](https://github.com/BlackF1re/pb626-linux/actions/runs/46124456613)
completed all four isolated kernel builds successfully. GNU size and file
sizes (bytes):

| Profile | text | data | bss | zImage |
| --- | ---: | ---: | ---: | ---: |
| Baseline | 7591711 | 2393288 | 220388 | 5548288 |
| Thumb-2 | 5334135 | 2397372 | 220388 | 5039200 |
| Dead-code elimination | 7453731 | 2355584 | 219300 | 5447296 |
| Cortex-A8 tuning | 7591775 | 2393288 | 220388 | 5548256 |

All four builds produced 62 modules. Thumb-2 is the strongest size candidate
(about 2.15 MiB less text), but these results do not establish physical boot,
module loading, E Ink correctness, resume or target timing. Keep production
kernel flags unchanged pending on-device qualification.


## Factory-derived native DVFS candidate (hardware acceptance open)

The native DTB uses the factory frequency grid in the normal 400–1008 MHz
policy (18 OPPs including the existing 624 MHz point). The source evidence
is the matching dvfs_table in the supplied stock script.bin/script0.bin,
stock rcS, and PocketBook Platform_A13 Kernel/arch/arm/mach-sun5i/cpu-freq.
Voltages use the factory upper-bound frequency bands: <=432 MHz 1000 mV,
<=576 MHz 1100 mV, <=624 MHz 1200 mV, <=864 MHz 1300 mV, <=912 MHz
1350 mV, <=1008 MHz 1400 mV. No overclock, no untested sub-1V OPP, no
1375 mV production setting from a short SHA test. The original display,
backup/FEL and 432 MHz/1200 mV charger DTBs are preserved.

The existing ondemand governor remains the default; stock interactive's
20 ms sampling and 80% boost threshold inform the candidate. The down
factor approximates a 100 ms maximum-frequency hold based on the actual
sampling-rate readback, limited to 1–5 intervals. It is not the stock
interactive algorithm and is not known to reduce energy. Retain thermal
QoS and saved governor choices. No SMP or schedutil port.

Source: https://github.com/pocketbook/Platform_A13/tree/master/Kernel/arch/arm/mach-sun5i/cpu-freq
and https://github.com/pocketbook/Platform_A13/blob/master/Kernel/drivers/cpufreq/cpufreq_interactive.c

Before merging/flashing as a normal daily-use release, qualify each OPP
and transitions on the actual reader, with RAM-only/read-only storage and
verified Menu/FEL recovery, checking actual frequencies/rail voltage,
CPU/AXI/AHB/APB clocks, thermal, SHA/NEON/VFP/RAM integrity, representative
UI/renderer latency, Wi-Fi and USB, power on battery and repeated deep
resume with same boot ID and retained memory. Lower frequencies, deeper
individual undervolt and dynamic bus divider changes are separate lab
experiments. The factory driver's coupled bus clock sequencing is not
ported: modern CCF topology differs and an incorrect divider can break
peripheral timing. No changes to suspend SRAM, SPL or PMIC resume ABI.
Compare energy per completed task and idle/deep currents before making
any efficiency or stability claim. Use pb626-diagnostics --power for
read-only policy, residency, clock and suspend counters.

### A13 PLL encoding regression (build #111)

RAM recovery with the native grid booted; all 17 tested OPPs except
768 MHz completed two SHA-256 measurements on an 8 MiB RAM file with
correct digests (0.81 s at 408 MHz, 0.34 s at 1008 MHz). 768 MHz was
observably slow; the next 816 MHz transition hung. A cold FEL restart
and direct 744→816 transition succeeded. Native boot hung; its DTB
readback matched the artifact. Native failure causality remains open.

The pinned NKMP search defaults max_n to 2^width irrespective of the
N offset. A13 pll-core has five bits and offset zero; the first exact
768 MHz candidate N=32,K=1 is truncated to zero. Set the A13/sun5i
core descriptor's explicit maximum to 31; 768 MHz selects N=16,K=2.
Do not change the generic driver, OPPs, voltage bands, governor, bus
dividers or suspend code. The host regression compiles the actual
pinned search and checks all 18 field round trips and unchanged tuples
for the other 17 rates. This establishes encoding, not electrical
stability. Retest RAM recovery with the native grid, including 768,
then native cold boot and repeated transitions before undervolting.

### RAM-only undervolt calibration

Physical retest #112 (63c13c2), same BusyBox 8 MiB SHA-256 and USB:
all 18 OPPs, 36 correct digests, 768 MHz 0.44 s, 14/17 shared means
identical, maximum difference +1.89%. Native #112 also booted and
passed a separate GNU SHA-256 trial. No power or endurance claim.

The UV lab is opt-in: Windows FEL modifies the recovery DTB in RAM
only (native grid plus the string uv-lab-v1 in pb626,emmc-backup).
The normal native and recovery DTBs do not expose the lab sysfs
attribute. cpufreq-dt accepts voltage changes only to an inactive OPP
from the fixed 408 MHz / 1 V anchor under userspace governor, in 25 mV
steps within nominal limits and >=1 V. Every successful trial restores
its original voltage before proceeding. No direct PMIC register writes,
no eMMC writes, no suspend, no deployment of candidate voltages.

In the Windows kit run pb626-uv-lab.py boot under bundled Python from
cold FEL; then sweep --port COMx with Python + pyserial and no PuTTY
connection. Each trial times 12 checks of the 8 MiB RAM file, checks a
separate random RAM file, and requires DCDC2 and frequency readback.
The host journal records pending before each trial; after a confirmed
hang cold boot the lab and use --mark-failed, or --retry-pending if
transport rather than hardware failed. Never repeat SPL in a power cycle.
Search from nominal downward, 1% time tolerance (minimum 0.02 s),
recheck slow points, stop at first failure or 1 V, add 25 mV margin
without exceeding nominal, confirm. Nominal and confirmation power
samples are separate from timing; USB ADC availability and battery
charging must be checked before drawing energy conclusions. Results are
provisional, not lifetime stability or a persistent table.
