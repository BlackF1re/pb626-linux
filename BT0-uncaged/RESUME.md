# PB626 retained-DRAM resume (AXP209)

Native firmware pairs a source-built SPL with the Megi kernel. AXP209 cache
carries resume metadata.

## ABI

The shared header pb626-resume-contract.h defines a one-shot record in
AXP209 data cache 0x04..0x0f:

| Register | Value |
| --- | --- |
| 0x04 | 0xa7 commit byte; zero disarmed |
| 0x05 | 0x80 OR last diagnostic code |
| 0x06..09 | exact physical cpu_resume, little endian |
| 0x0a..0c | 20-bit ZQ, factory byte order |
| 0x0d..0e | normalized DCR (0x305d, x16 2048-Mbit DDR3) |
| 0x0f | CRC-8/ATM over registers 0x06..0x0e |

Linux invalidates old metadata, prepares PMIC, writes and reads back the
unarmed payload, then commits after saving the CPU context. SRAM disables
host ports, enters self-refresh, holds pads, and writes the factory rail
mask. If power does not disappear within a second, SRAM attempts marker
invalidation before watchdog reset. A failed bus cannot guarantee that
invalidation; the SPL's consume and pad checks remain essential.

Native SPL checks eGON before cache access; Menu/FEL has priority. Resume selection
follows I2C setup and precedes cold PMIC IRQ, GPIO and voltage configuration.
ARM/Thumb consumer tests model cache I/O and stop before DRAM clock setup; TWI and DDR are outside their scope.

It consumes and verifies the marker before recovery, checks CRC, the exact
paired address, DCR and retained pads. No DDR reset or RAM sizing is permitted
on the retained path. A watchdog bounds recovery. Linux restores the first 64
training bytes. Full firmware builds Linux first, derives CPU-RESUME-PHYS from
System.map, checks the kernel-stage digest and commit, and includes the address
in SPL build/cache.

Standalone SPL builds have no paired address and cannot resume. Do not mix
artifacts.

## Diagnostics

pb626-resume-status reads PMIC cache byte 0x05 via a read-only regmap-bypassed
kernel attribute. Codes 16–21 identify preparation, commit, abort, missing marker,
invalid record and cache I/O. Codes 8–15 track retention and handoff.
**Note:** code 14 records arrival at cpu_resume; confirm return using the same boot ID and retained memory.

## Qualification

Verify boot ID, retained memory, repeated power-key wake, eMMC integrity,
peripheral recovery, rail/current measurements, watchdog and Menu/FEL recovery.
Factory evidence establishes ZQ byte order, pads and rail mask. Test MCR/DLL/clock
operations per [suspend acceptance](../docs/developer/SUSPEND.md).
