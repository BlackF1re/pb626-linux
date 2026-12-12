# Uncaged SPL

Primary bootloader for late ELAN/eMMC PB626 A13. The full firmware builds
a native source SPL paired to the exact linked kernel resume address.
See [source provenance](SOURCE.md), [resume ABI](RESUME.md),
[boot chain](../docs/developer/BOOT.md), [LED codes](../docs/developer/BOOT.md#spl-led-error-codes)
and [machine-code validation](emulator/README.md).

Earlier cold Menu/FEL and deep-resume trials succeeded. External SD recovery failed.
Flash only the paired installer on the supported board. Keep original backup, calibration and
working FEL recovery. See [hardware acceptance](../docs/developer/QUALIFICATION.md).

## Build and reference

`build-from-source.sh` builds the pinned U-Boot variants;
`build-fel-host.sh` builds host FEL tools. Firmware workflow binds kernel
and resume SPL. Standalone SPL supports cold boot only. The private historical lab
reference is 24576 bytes, SHA256:
7543ab1379d19cd07cd01e7ea3ff7d257aada22f770d0e937a6ae0605732a38f.

For local reference reconstruction (Python, clang, ld.lld, llvm-objcopy):
    python3 BT0-uncaged/build.py /path/to/pb626-spl.bin BT0-uncaged.bin
    python3 BT0-uncaged/test_hook.py BT0-uncaged.bin

Expected SHA256: 1da6d425de2f17d65c0b2f0fd9e33245f6662c551773b367a28f9c60e404a3d6.
The reference stays private pending exact source recovery. The installer uses source-built paired firmware.

## Recovering the original lab SPL from the installed uncaged binary

If the original input is lost but the exact tested 24576-byte BT0-uncaged.bin
is available, reverse the documented binary changes:

    python3 BT0-uncaged/build.py --recover-base BT0-uncaged.bin pb626-spl.bin

Or extract the exact historical uncaged SPL from its verified **native** user-area backup:

    dd if=pb626-emmc-user.img of=BT0-uncaged.bin bs=512 skip=16 count=48
    python3 BT0-uncaged/build.py --recover-base BT0-uncaged.bin pb626-spl.bin

Verify both intermediate and final SHA-256 hashes. The procedure reads backup files only.
Startup LED animation runs on cold boot; FEL/resume skip it. Watchdog may truncate resume error codes.
