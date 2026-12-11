# Windows installation and recovery

Windows 10/11 x64, built-in PowerShell 5.1. No WSL, Python
installation, MSYS2 or usbipd required. Extract the complete
`pb626-windows-installer` from a successful Firmware run onto NTFS;
double-click `PB626.cmd` and accept administrator elevation.

**Late ELAN/eMMC only.** Keep verified same-CID backup, factory
WBF/VCOM and independent cold Menu/FEL. A failed BT0 write may prevent
FEL; a backup alone cannot recover an inaccessible device.

## First use

1. Run Validate offline. Prepare FEL inputs if needed.
   The verified historical FEL SPL is downloaded from its author.
   If unavailable, place verified `uboot.bin` or `pb626-spl.bin`
   in `fel-inputs`. The tool checks the expected SHA-256.
2. Cold power off, unplug, hold Menu and connect USB.
   If FEL lacks a driver, use the console's Zadig 2.9 offer:
   Options → List All Devices → **1F3A:EFE8** → WinUSB.
   Never replace other USB drivers.
3. Run RecoveryTest, Preflight and a complete Backup before Install.
   Reuse running RAM recovery while the device remains powered.
4. Install erases native rootfs user files. Enter the root password and
   explicit approval (default cancel).
   The console checks manifests, board/CID/layout, random 4 MiB
   TCP transfer, WBF/VCOM and same-run SPL authorization.

The exact Zadig 2.9 SHA-256 is
`4ecaa95df3da3621486a043aef8b3050b8bafe7c901402871e816229ef82039b`;
a matching copy beside PB626.cmd can be used offline.

## Actions

| Action | Purpose |
| --- | --- |
| Validate / Prepare | Verify kit offline / prepare verified FEL inputs |
| Recovery / RecoveryTest | RAM-only boot / identity, transport and read-only samples |
| Preflight | Check target and backup before writes |
| Backup / ResumeBackup | Complete or resume full dump |
| Install | Paired rootfs, kernel/DTB, modules and resume SPL |
| Restore | Restore verified dump; destructive |
| NameUsbAdapter | Rename native tether adapter to reader hostname |

```powershell
.\PB626.ps1 -Action Validate
.\PB626.ps1 -Action Backup -DataDir D:\PB626
.\PB626.ps1 -Action Install -BackupDir D:\PB626\backup-verified
.\PB626.ps1 -Action Recovery -UsbProfile RNDIS
```

Without a verified backup Install requires an explicit final warning
and confirmation. Isolated BT0, kernel or rootfs updates are not enabled
for this paired package. Menu 0 cancels. Prompts and results use sounds
when Windows audio is available.

## USB and recovery

- Windows 11: NCM; Windows 10: RNDIS. Auto selects; override with
  `-UsbProfile NCM` or `RNDIS`. Both retain ACM.
- If NCM parent 0525:A4A7 is incorrectly bound to ELMO GMAS or another
  COM driver, select USB Composite Device using Device Manager and
  `C:\Windows\INF\usb.inf`. Keep the reader powered; use
  `-UseRunningRecovery`. Do not delete unrelated drivers.
- FEL initializes DRAM once and verifies 64 KiB RAM chunks. **Never
  repeat SPL in one power cycle.** The launcher configures only the
  matching adapter, 169.254.62.2/30, and removes the address on exit.
  No default route, firewall exception or sharing is added.

## Interruption and data integrity

Write order: rootfs, kernel/DTB, BT0 last. Each changed chunk is synced,
relocked and read back with SHA-256. RecoveryTest uses read-only 4 MiB
samples of user/boot0/boot1; it does not test destructive writes.

On interruption, keep the reader powered. R reconnects to existing
recovery; F is only for a device already powered off. No automatic
write retry or deliberate power cycle of a partially flashed device.

Private session journals pin operation, CID and input manifest, not
passwords or payloads. Matching chunks are skipped; partial backup
chunks are rechecked. A complete backup has SHA256SUMS only after
all regions verify. A new launcher session asks for the password again.

## Transfer and provenance

Rootfs gzip uses independent 4 MiB members; map v3 indexes required
extents with SHA-256. Windows scans up to 32 adjacent chunks, sends only
changed members. Offline Validate checks every member; native install
reads only selected members. Linux retains the streaming path.

Host tools include pinned sunxi-tools source
(`0237931bb3d66de17c441a3c94d0e4b39e1308d1`, MMU patch), portable
Python and required DLLs. Zadig installs Microsoft's WinUSB driver;
[Zadig source](https://github.com/pbatard/libwdi/tree/v1.5.1).

Verify normal cold boot and Menu/FEL after Install. Software validation
does not qualify physical USB, reduced-voltage battery operation or deep
sleep. See the repository's hardware acceptance guide.
