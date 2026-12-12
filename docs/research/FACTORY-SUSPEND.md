# Factory suspend/resume reverse-engineering evidence

Static ARM disassembly of the private 5.20.1157 filesystem archive and first
68 MiB of eMMC, using LLVM and ELF symbols/PLT relocations. Raw inputs remain private; offsets locate evidence.

## Boot and memory identification

| Object | File offset / size | SHA-256 |
| --- | --- | --- |
| eGON.BT0 1.5.0 | 0x2000 / 0x5400 | 245b81edb1f1ffa51738f33548f793500f2fab9b00c150df9f1ee78b81667824 |
| eGON.BT1 1.5.1 (identical copies) | 0x12a6000, 0x12e6000 / 0x38000 | 3698c3aa4e809898bdbebd172a66b9214872235d8dc6680363335cdf29c30227 |
| boot/bImage | raw ARM Linux 3.0.8+, 2013-06-20 | 0f902e9e6e5bc6307ccd73078f64049b2d2621cc05be5864802c42768e9f3b7a |
| boot/script.bin | FEX | 6133d6d7d3042d88d0b23b65490cc6a9f134002e0b0176e0dea51e51bdc09bc2 |
| SquashFS libhwconfig.so | ELF | 4aa21007769bffd83a1af101084fb05235c26e58c06316339356ac052bb5d705 |
| SquashFS libinkview.so | ELF | 9f08bfbfc6ac3d8cfed8e3e2c67eb6a81a728762a5cb10f1dab2c1977e9f0422 |
| SquashFS monitor.app | ELF | 3b731bdb5e4fa20b7a1ace80c0aba2830c53e8e942f60003daff360d8ab62037 |

Both eGON header checksums recomputed successfully. The two BT1 copies are
byte-identical. BT0 embedded DRAM parameters at 0x38 specify DDR3, 408 MHz, one
rank, density 2048 Mbit, device I/O width 16, bus width 16, CAS 9, size 256
MiB. The FEX differs (x8, size 512 MiB). The BT0 header agrees with
observed physical RAM.

The on-disk BT1 header (0x4c) specifies x8 / 512 MiB. BT0 0x4e88 reads its
80-byte block and selects direct initialization or geometry detection (0x4d04).
The detection path probes bus/rank and memory aliasing, reduces density as needed,
and writes working values to its header via 0x1c18.

On normal boot, 0x874–0x878 invokes 0x1c28, copying the resulting 80-byte block
to loaded BT1 at 0x4240004c. Downstream FEX/ATAG rewriting remains unverified.
Use the observed board geometry and qualified timings. Retained resume must
avoid DDR reset and destructive sizing, preserve RAM and validate live DCR against the paired kernel/SPL.

## Factory userspace and kernel

- libhwconfig.so device_suspend (0x5b38), platform 14 path: argument zero
  selects partial, nonzero selects mem in /sys/power/state. Temporarily
  changes the CPU governor to performance and back to interactive.
- libinkview.so GoSleep (0x74d8c) checks player/audio/TTS/browser,
  scanning/recognition, charging/USB/USB host, network activity,
  Bluetooth activity, input/user action and pending E Ink updates.
  hw_ban_suspend uses monitor IPC; hw_sleep coordinates sensor and display.
- monitor.app do_suspend (0x28458): scans /proc/*/cmdline for login shells,
  tries a mutex, checks ban_suspend_for monotonic deadline, optionally
  sets an alarm, checks SD state and reads/writes /sys/power/wakeup_count,
  calls sync, saves/restores LED state, calls device_suspend at 0x288f0,
  and records sleep elapsed time. setalarm (0x36360) uses RTC operations.
- Kernel raw file offset 0x3aab0 distinguishes normal standby (type 1,
  copies a 0x27c8-byte SRAM payload, calls it) from super standby (type 3).
  The latter stages a resume image in DRAM at virtual 0xc0100000 and
  saves the first 64 DRAM bytes; the embedded resume code at file offset
  0x42ae0 restores these bytes from physical 0x40110400 and restores SRAM.
  Factory partial uses a BSP-specific standby state.
- epdc_suspend (0x434 in epdc.ko) waits for pending LUT activity and may
  return -EBUSY. ELAN suspend (0x1f68) stops work and powers touch down
  except one state; resume resets it.

## Factory BT0 retained DRAM path

The factory BT0 contains this branch:

- 0x4b64: reads DRAMC SDR_DPCR (pad retention flag); when retained,
  deasserts controller reset while preserving DDR3 state.
- 0x4c40: tests the flag again, sets the super-standby flag at SRAM 0x51c8.
- 0x4c58–0x4ccc: reads AXP209 registers 0x0c, 0x0b, 0x0a, assembles
  the saved 20-bit ZQ calibration and writes DRAM ZQ control.
- 0x4cd4: clears pad hold, followed by DQS training (0x49b0); failure
  is checked. Host ports are configured and size derived from DCR.
- 0x818–0x82c: if super-standby flag is 1, arms watchdog then transfers
  control to physical 0x40100000 through the branch helper at 0x50f0.
  It bypasses normal BT1 loading. The vendor kernel stages the
  resume trampoline at that address, as corroborated above.

Factory uses PMIC scratch registers and a fixed trampoline; pinned Megi uses
RTC GP0..3 for ZQ, cpu_resume, SUSP magic and DCR. Native boot uses the paired
physical address and [AXP209 resume ABI](../../BT0-uncaged/RESUME.md).

Require exact x16 geometry, pad retention and matching metadata; preserve RAM
and the first 64 training bytes, prioritize FEL and bound failure recovery.

## 2026-11-29: A13 handoff transport discrepancy

Full firmware run 46186516707 (320fdccf) passed build/model tests.
Five PM_DEBUG stages succeeded on the reader. Deep sleep returned to a new Linux boot ID. GP4 was zero before and after.
The 4 MiB locked-memory test never returned; ext4 replayed its journal.
Physical resume failed.

Independent ARM disassembly of the supplied factory BT0 and raw bImage
confirmed the SHA-256 hashes above and the matching producer/consumer:

| Factory bImage file offset | Observed operation |
| --- | --- |
| 0x411fc–0x41258 (also 0x4598c–0x459e8) | Read DRAMC ZQSR (+0xb0), mask to 20 bits, write little-endian bytes to AXP209 data cache 0x0a, 0x0b, 0x0c via TWI. Retry on failure. |
| 0x41278–0x41280 | After successful cache writes, invoke DRAM retention helper, set DRAMC MCR bit 28 and update five DLL controls. |
| 0x40f98–0x40fec | Disable 31 host ports, precharge (0x15), self-refresh (0x12), assert DPCR bit 0. |
| 0x3f3c0–0x3f3ec | Retained DRAM entry, additional standby setup, then PMIC sleep. |
| 0x40d4c–0x40de4 and 0x40de8–0x40e80 | Read/modify/write AXP209 0x31 with bit 3, then 0x12 with mask 0x5b cleared, then WFI. |

BT0 file-relative 0x4b64 and 0x4c40 check DPCR bit 0.
0x4c58–0x4ccc reads PMIC 0x0c, 0x0b, 0x0a and reconstructs the same
20-bit ZQ value, writes ZQCR0; 0x4cd4 releases pad hold; 0x4cdc runs
training. 0x818–0x82c tests the standby flag, arms watchdog, jumps to
0x40100000 (literal 0x4010f000 at 0x908 minus 0xf000 at 0x7f8).

Megi assumes battery-backed RTC GP registers at 0x01c20d20
through 0x01c20d2c; PR20 adds 0x01c20d30. A13 User Manual v1.2
section 11.2 and v1.5 section 10.2 do not list them in the timer
block: the table goes from +0xa0..0xa8 to CPU_CFG at +0x140.
The board has an external PCF8563; GP-register retention is unverified.

References:
- https://bootlin.com/~maxime/pub/datasheet/A13%20user%20manual%20v1.2%2020130108.pdf
- https://linux-sunxi.org/images/3/3d/A13_User_Manual_v1.5_20150510.pdf
- https://dl.linux-sunxi.org/AXP/AXP209_Datasheet_v1.0en.pdf

The watchdog patch checks handoff readback before entering SRAM, including magic
after arming. A mismatch unwinds PMIC/clock state without cutting power.

AXP209 cache replacement requirements: audit ownership, preserve ZQ byte order,
pair linked physical cpu_resume, consume metadata before destructive initialization
and reject stale, partial or failed-I2C records.

### Native AXP209 implementation

The kernel/SPL protocol uses
factory ZQ byte order and a checksummed, one-shot PMIC record. The full build
pairs the exact physical cpu_resume. The fatal SRAM path attempts PMIC marker
invalidation and uses timer1 for the rail-cut grace interval.

Factory MCR bit 28 and DLL disable operations after pad hold remain
hardware-sensitive, and their necessity and rollback have not been qualified on
this firmware. The native record's ownership in third-party/stock firmware is
not established; do not mix artifacts.
