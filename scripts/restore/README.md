# eMMC backup and restore: format and safeguards

**Normal installation/backup/restore: [Windows firmware console](https://github.com/BlackF1re/pb626-linux/blob/main/docs/user/INSTALL.md).**

Emergency serial transport: use the tested ELAN / Samsung 8WPD3R board with
elan-emmc-backup. eMMC stays read-only and unmounted until restore. Use PowerShell
7.4+ and all files from pb626-emmc-tools. Verify SHA256SUMS (older artifacts have
SHA256SUMS.fast for the ARM helper). The original differential restore was tested
on hardware; the new receiver and CID adaptation await tests. A single raw
SerialPort BaseStream handles line framing and binary payloads.

## Backup format

All files are required in a private directory:

| File | Contents |
| --- | --- |
| pb626-emmc-user.img | 15,269,888 sectors × 512 bytes |
| pb626-emmc-boot0.img / pb626-emmc-boot1.img | 8192 sectors × 512 bytes each |
| pb626-emmc-ext-csd.bin | 512-byte EXT_CSD snapshot |
| pb626-emmc-cid.txt | Original card CID |
| SHA256SUMS | SHA-256 of all files |

A restorable backup requires the final manifest. Each 4 MiB block is verified; full files are compared with independent device hashes. Restore checks sizes, hashes, CID, geometry,
EXT_CSD, unmounted/read-only state and RAM USB transfer. Write requires -Write and
the exact RESTORE CID confirmation.
Only differing blocks are written (gzip if smaller). Payloads verify before writes;
regions relock and three full readback hashes must match before poweroff.
**Note:** Restore reads and checks EXT_CSD without programming it; RPMB and other hardware-specific state are excluded.
Recovery requires working FEL entry.

Legacy backups without a CID file require -ExpectedCid ORIGINAL_CID. -AllowOtherCard overrides CID only and copies device-specific data; it is unsupported on unverified boards. Never bypass geometry, identity or checksum failures.

Do not publish dumps, CID, credentials or proprietary calibration.
