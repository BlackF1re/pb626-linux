# PB626 ELAN/eMMC kernel policy

Target: single-core Allwinner A13, 256 MiB RAM. The pinned Megi baseline uses
explicit enable/module/disable requests in scripts/build/configure-megi-kernel.sh.
Check resolved Kconfig after olddefconfig and cache restore. Negative checks reject y and m.
Native Debian and RAM recovery share the kernel; DTBs select hardware bindings.
SUN5I_PM, ARM_CPU_SUSPEND and the paired resume SPL are required. Suspend is enabled without a qualification marker.

## Hardware

- Keep the E Ink V4L2 driver, TPS65185, CMA, VB2, MBUS DMA, panel GPIOs,
  backlight, ELAN and power/thermal/RTC support built-in. No change to
  waveform, VCOM, panel drive, queue size, pin timings or charger logic.
  The opt-in charger-only UI uses the built-in panel; recovery deliberately
  leaves it unbound, with the established PB4 off hog.
- Keep the internal EHCI/OHCI host and rtl8xxxu for Wi-Fi. External MUSB is gadget-only, with configfs ACM and opt-in RNDIS; RAM recovery also uses NCM. No mass storage. Recovery disables the internal host and I2C2 while retaining the shared PHY and SRAM. Legacy touchscreen probes are disabled.
- Disable inherited video decoder, conventional display engine and SPI2
  in all normal DTBs. The possible NOR is unconfirmed on this eMMC unit;
  MTD, SPI NOR and the SPI controller are diagnostic modules, with no
  automatic probe. A separate diagnostic DTB can opt in if read-only
  hardware inventory justifies it. No regulator GPIO/polarity changes.
- Keep Mali active in native/RAM DTBs and DRM/Lima as modules; native
  autoload remains blacklisted, and explicit modprobe lima can test it.
  No standard sun4i DRM KMS, legacy framebuffer or fbcon; keep VT for Xorg.

## Multimedia and inherited defaults

The earlier resolved kernel (artifact 15105283721) had DVB_CORE
built in, 115 DVB frontend modules, 38 tuner modules and one DVB SPI module,
totaling 2,653,016 bytes of module files. EXPERT changes the default of
MEDIA_SUPPORT_FILTER. Enable that filter explicitly and retain platform V4L2,
the E Ink output driver and its DMA-contiguous VB2 backend.

Disable camera, analog/digital TV, radio, SDR, media tests and automatic ancillary
selection. Reject DVB/tuner modules. Preserve timings and DMA queue. Measure zImage
size and runtime memory separately from module storage.

## Memory and scheduling

The DT and kernel fallback specify a reusable 32 MiB CMA pool within the lower 256 MiB. Do not shrink the eight V4L2 scanout buffers.
Measure CmaTotal/CmaFree and test repeated allocations under memory
pressure with and without Lima before reducing further.

EXPERT enables BASE_SMALL and -Os. Use SLUB, stack protector strong, standard
syscall/IPC, namespaces, seccomp and modules. Enable MGLRU and PSI; compare LRU
implementations through /sys/kernel/mm/lru_gen/enabled. Keep debugfs and memory,
power and Wi-Fi diagnostics. Enable memory, PIDs, fair CPU and block IO cgroups;
disable eBPF syscall/attachment, legacy device controller, RT groups and autogroup.
Classic socket filters remain available. Apply cgroup v2 limits in userspace.

Use HZ=100, NO_HZ_IDLE and high-resolution timers; verify touch, ACM and E Ink
latency. Retain cpufreq/cpuidle, thermal protection and suspend. Zram: 128 MiB logical,
LZ4, per-entry tracking with access timestamps, swappiness=100; no backing disk,
recompression or zswap. **Note:** size is allocated on demand; monitor mm_stat and pressure.

## Network and storage

Stateful nftables with inet/IPv4/IPv6, NAT and common rules remains modular.
Remove legacy IP sets/xtables, protocol-specific conntrack/NAT helpers, flow
offload, multipath TCP and unused nft queue/OSF/forwarding extensions.
WireGuard, TUN (OpenVPN), IPsec ESP/XFRM and IPv4/IPv6 policy routing are available
on demand. USB sharing uses nftables NAT/filter.

No SCSI/USB storage, F2FS, NBD, CUSE or unused sensors. Retain AUTOFS_FS for systemd. Keep ext4
built-in and VFAT, loop, FUSE as modules. See [storage and recovery constraints](../user/SYSTEM.md#storage-and-experiments).

## Qualification

Compare the paired artifacts to the last known-good kernel:
- resolved config, zImage/module sizes, DTB CMA/status and module ABI;
- native desktop, authenticated USB console and read-only FEL rescue;
- eight-buffer E Ink restart under memory pressure, frontlight and touch;
- Wi-Fi reconnect, IPv4/IPv6, nft inet rules and the chosen VPN;
- Lima explicit load/unload, memory pressure, thermal/charging telemetry;
- idle power and timer IRQ rate, zram mm_stat, /proc/pressure, meminfo,
  slabinfo and loaded modules after the same workload.

Keep verified recovery and native images until these checks pass.

## Debian 13 userspace compatibility

Native Debian uses systemd and iwd. Keep FHANDLE, POSIX_TIMERS,
KCMP, TMPFS_XATTR, TMPFS/EXT4 POSIX ACLs and AUTOFS_FS for standard systemd
interfaces. The legacy UEVENT_HELPER_PATH is empty, firmware user-helper
fallback is disabled, and the independent FEL recovery remains supported.
Explicit keys, AF_ALG hash/skcipher, AES, ECB/CBC, HMAC/CMAC, MD5/SHA1/SHA2,
RSA and X.509/PKCS8 support cover the iwd kernel crypto contract.

See [native system](../user/SYSTEM.md) and [qualification](QUALIFICATION.md).

## Cortex-A8 compiler qualification

The A13 Cortex-A8 lacks ARMv8 AES/PMULL acceleration. Disable CRYPTO_AES_ARM_CE
and CRYPTO_GHASH_ARM_CE; retain generic AES and ARM bit-sliced NEON.

The resolved configuration in full qualification run 46084101571 confirmed that
SMP and KALLSYMS_ALL were disabled; Thumb-2, dead-code/data elimination
and Cortex-A8-specific tuning require separate experiments. The
`kernel-size-audit` option in [Developer experiments](BUILD.md) builds the
baseline and each candidate in independent trees, reports vmlinux and
compressed kernel sizes, and verifies the kernel policy after resolving
Kconfig.

Candidate builds use isolated caches and stay outside the flash kit. Keep Thumb-2 and experimental dead-code/data
elimination out of production pending boot, recovery and driver tests. Preserve
taskstats, Wi-Fi debugfs, wakelock ABI, module version checks and compatibility facilities.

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

All four builds produced 62 modules. Thumb-2 reduced text by about 2.15 MiB.
Keep production flags pending on-device qualification.


## Native DVFS

The native DTB uses the factory-derived 18-frequency grid (408–1008 MHz)
and the distribution voltage profile documented in [DVFS](../research/DVFS.md).
DCDC2 is constrained to 900–1400 mV in native boot. Recovery, display
bring-up and charger retain the original tables and rail constraints.
See [DVFS selection and limits](../research/DVFS.md#selection-and-limits) for test status.

Ondemand defaults to 20 ms sampling and 80% boost threshold, derived from stock
interactive. The down factor approximates a 100 ms maximum-frequency hold using
sampling-rate readback (1–5 intervals). Energy effects await measurement.
Retain thermal QoS and saved governor choices; SMP and schedutil remain disabled.

Source: https://github.com/pocketbook/Platform_A13/tree/master/Kernel/arch/arm/mach-sun5i/cpu-freq
and https://github.com/pocketbook/Platform_A13/blob/master/Kernel/drivers/cpufreq/cpufreq_interactive.c

Follow [DVFS methodology](../research/DVFS.md#method-and-results) and
[hardware acceptance](QUALIFICATION.md). For clock changes also verify
CPU/AXI/AHB/APB rates, UI/renderer latency and Wi-Fi/USB timing.

Lower frequencies, deeper undervolting and dynamic bus dividers are lab experiments.
Modern CCF topology requires independent validation of coupled bus clock sequencing.
Preserve suspend SRAM, SPL and the PMIC resume ABI. Measure energy per task and
idle/deep currents.

Use pb626-diagnostics --power for read-only policy, residency, clock and
suspend counters.

### A13 PLL encoding regression (build #111)

Baseline #111 returned correct digests at 17 of 18 OPPs. At 768 MHz execution
slowed; the following 816 MHz transition hung. A cold FEL restart and direct
744→816 transition succeeded. Native boot also hung despite matching DTB
readback; its cause remains unproven. See the [baseline measurements](../research/DVFS.md#factory-derived-baseline).

The pinned NKMP search defaults max_n to 2^width irrespective of the N offset.
A13 pll-core has five bits and offset zero; the first exact 768 MHz candidate
N=32,K=1 is truncated to zero. Set the A13/sun5i core descriptor's explicit
maximum to 31; 768 MHz selects N=16,K=2. Do not change the generic driver,
OPPs, voltage bands, governor, bus dividers or suspend code.

The host regression checks all 18 field round trips and unchanged tuples for the
other 17 rates using the pinned search. Corrected RAM baseline #112 passed all 18.
See [DVFS](../research/DVFS.md#selection-and-limits).
