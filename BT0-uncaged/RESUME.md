# PB626 retained-DRAM resume (AXP209)

The native firmware pairs a source-built SPL with the exact Megi kernel.
The AXP209 cache carries resume metadata instead of the unvalidated RTC GP
transport. Earlier images passed individual deep-resume trials; the current
image still requires [physical acceptance](../docs/developer/QUALIFICATION.md).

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

Native SPL checks eGON before cache access; Menu/FEL has priority. The resume
decision runs after I2C setup but before cold PMIC IRQ, GPIO and voltage
configuration. The executable ARM/Thumb consumer tests model cache I/O and stop
before DRAM clock setup; they do not model TWI or DDR.

It consumes and verifies the marker before recovery, checks CRC, the exact
paired address, DCR and retained pads. No DDR reset or RAM sizing is permitted
on the retained path. A watchdog bounds recovery. Linux restores the first 64
training bytes. Full firmware builds Linux first, derives CPU-RESUME-PHYS from
System.map, checks the kernel-stage digest and commit, and includes the address
in SPL build/cache.

Standalone SPL builds have no paired address and cannot resume. Do not mix
artifacts.

## Diagnostics

pb626-resume-status reads PMIC cache byte 0x05 via a read-only
regmap-bypassed kernel attribute, not /dev/mem. Codes 16–21 distinguish
preparation, commit, abort, missing marker, invalid record and cache I/O.
Codes 8–15 track retention and handoff. 14 means reaching cpu_resume,
not successful return. Missing diagnostics remain inconclusive.

## Qualification

Verify same boot ID, memory signatures, repeated power-key wake,
eMMC integrity, peripheral recovery, rail/current measurements,
watchdog recovery and independent Menu/FEL recovery. Factory evidence
establishes ZQ byte order, pads and rail mask, not every MCR/DLL/clock
operation on our modified firmware. Host and SRAM model tests cannot
certify electrical retention. See [suspend policy and acceptance](../docs/developer/SUSPEND.md).
