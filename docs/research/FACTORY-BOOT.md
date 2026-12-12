# PB626 Plus ELAN/eMMC — factory boot chain

Static reconstruction from the first 68 MiB of factory eMMC and the system archive.
eGON checksums and FAT files verified. RAM addresses are physical; range ends are
exclusive. The BootROM path is inferred from the storage layout.

## Storage

Samsung 8WPD3R eMMC, 512-byte sectors; 256 MiB DRAM (0x40000000–0x50000000).
Hardware eMMC boot0/boot1 are zero-filled; PARTITION_CONFIG=0.
The eGON bootloaders occupy the User Area.

| Object | LBA | eMMC offset | Size |
|---|---:|---|---:|
| MBR / EBR | 0 / 1–6 | 0x00000000 / 0x200–0xc00 | 512 bytes/sector |
| eGON.BT0 | 16–57 | 0x00002000 | 0x5400 |
| eGON.BT1 | 38192–38639 | 0x012a6000 | 0x38000 |
| Identical BT1 copy | 38704–39151 | 0x012e6000 | 0x38000 |
| p2, FAT16 | 73728–139263 | 0x02400000 | 32 MiB |
| p7, stock root | 204800–275455 | 0x06400000 | 70656 sectors |
| p8, stock applications | 275456–776191 | 0x08680000 | 500736 sectors |
| p1, stock user data | 1009664–15269887 | 0x1ed00000 | 14260224 sectors |

Verified BT0 checksum 0x9cc6b83a; BT1 checksum 0xdf3154dc.
Fallback to the BT1 copy remains unverified.

## Sequence

1. **BootROM → BT0.** BootROM loads BT0 from User Area LBA 16 into SRAM.
   BT0 branches to 0x02c8, configures CPU and stack 0x8000.
   DRAM parameters: 80-byte block at 0x38, DDR3, 408 MHz, rank 1,
   I/O 16, bus 16, CAS 9, 256 MiB; TPR0=0x42d899b7,
   TPR1=0xa090, TPR2=0x22a00.

2. **BT0 → BT1.** Code 0x0388–0x0524 reads the header from LBA 38192,
   then 448 sectors into 0x42400000 and checks the checksum. It stops MMC,
   disables MMU/caches, copies live DRAM parameters (80 bytes) from 0x38
   to 0x4240004c and transfers control to BT1 (0x088c).
   The on-disk BT1 header specifies 512 MiB; BT0 updates it in RAM.

3. **BT1 → boot.axf.** BT1 starts at 0x42400000 (branch 0x424082d0).
   It sets SVC=0x42600000, IRQ=0x42680000, SYS=0x42700000 stacks;
   copies vectors to SRAM 0x0–0x84 and routines to 0x400–0x7c58.
   MMU table 0x8000–0xc000; allocator 0x43600000–0x44600000.
   Initializes storage and FAT, loads c:\script.bin (fallback c:\script0.bin)
   into 0x42f00000, loads c:\boot.axf and ELF sections, then calls eGon2app
   BootMain 0x428005f4 (ELF e_entry is 0x428001c4).
   ELF RAM 0x42800000–0x428051c0.

4. **boot.axf → payload.** BootMain selects linux.ini or recovery.ini.
   Normal configuration loads c:\linux\bImage into 0x40008000, maximum
   0x800000 bytes. Function 0x42800420 loads the specified segments.
   img_base is the load address; kernel_base is the independent entry address
   (default 0x40008000); para_base defaults to 0x40000100.
   Function 0x42800314 writes ATAG_CORE, CMDLINE, NONE.
   memcpy at 0x42800584 copies 0x10000 bytes from 0x42f00000 to 0x43000000.
   Call 0x4280473c issues SVC #6.

5. **BT1 SVC #6 → kernel.** Vector 0x08 → 0x42424120 → 0x424223b0 →
   dispatcher 0x4240bdac → case 6 0x4240c16c → function 0x4240d960.
   Stops storage, DMA, timers, LRADC and interrupt controller; masks IRQ/FIQ
   and disables MMU/D/I-cache. Final branch: BLX r3 at 0x4240d9c4.
   Normal path: r0=0, r1=0xda7, r2=0x40000100, r3=PC=0x40008000,
   privileged System mode. Factory Image sets r0=0, r1=0xda8,
   r2=0x40000000 and CPSR_c=0xd3 (SVC).

6. **Linux 3.0.8 → stock userspace.** Factory kernel is an uncompressed Image.
   Normal INI passes root=/dev/mmcblk0p7 init=/init rootwait.
   rcS mounts p2 (/boot), p8 (/ebrmain), p9 (/mnt/secure), loads drivers
   and starts /ebrmain/pocketbook.

## Factory p2 files

| File | Start LBA | Offset | Size, bytes |
|---|---:|---:|---:|
| script.bin | 74201 | 0x0243b200 | 33512 |
| script0.bin | 75345 | 0x024ca200 | 33512 |
| linux/linux.ini | 75425 | 0x024d4200 | 310 |
| linux/bImage | 77485 | 0x025d5a00 | 4039956 |
| boot.ini | 89381 | 0x02ba4a00 | 106 |
| boot.axf | 96521 | 0x02f21200 | 53312 |

FAT16: 4 sectors/cluster, two identical FATs. LBAs describe the inspected
snapshot. Write new files through FAT.

## Native boot

BT0-uncaged loads Linux directly from User Area LBA 80; see [boot chain](../developer/BOOT.md).
Keep original dumps private. The former AXF path loaded a 7602960-byte zImage at 0x42000000, overlapping
BT1 and its stacks before SVC #6. FEL bypasses BT1.
