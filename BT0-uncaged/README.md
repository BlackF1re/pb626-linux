# Uncaged SPL

Primary bootloader for late ELAN/eMMC PB626 A13. The full firmware builds
a native source SPL paired to the exact linked kernel resume address.
See [source provenance](SOURCE.md), [resume ABI](RESUME.md),
[boot chain](../docs/developer/BOOT.md), [LED codes](../docs/developer/BOOT.md#spl-led-error-codes)
and [machine-code validation](emulator/README.md).

Cold Menu/FEL and individual deep-resume trials have succeeded on the reader.
The current image still requires complete physical qualification; see the
[hardware acceptance](../docs/developer/QUALIFICATION.md). External SD recovery failed. Use the complete same-run
Windows installer; never flash an unrelated board or a standalone SPL.
Keep original backup, calibration and a working FEL recovery route.

## Build and reference

`build-from-source.sh` builds the pinned U-Boot variants;
`build-fel-host.sh` builds host FEL tools. Firmware workflow binds kernel
and resume SPL. The standalone build is not paired and cannot resume.
The private lab SPL is a reference, not the factory BT0 or current
production candidate. Exact 24576-byte input SHA256:
7543ab1379d19cd07cd01e7ea3ff7d257aada22f770d0e937a6ae0605732a38f.

For local reference reconstruction (Python, clang, ld.lld, llvm-objcopy):
    python3 BT0-uncaged/build.py /path/to/pb626-spl.bin BT0-uncaged.bin
    python3 BT0-uncaged/test_hook.py BT0-uncaged.bin

Expected SHA256: 1da6d425de2f17d65c0b2f0fd9e33245f6662c551773b367a28f9c60e404a3d6.
The binary reference is not distributed; exact dirty source is unresolved.
Only source-built paired firmware is installed by the current kit.

## Recovering the original lab SPL from the installed uncaged binary

If the original input is lost but the exact tested 24576-byte BT0-uncaged.bin
is available, reverse the documented binary changes:

    python3 BT0-uncaged/build.py --recover-base BT0-uncaged.bin pb626-spl.bin

Or extract the installed SPL from an existing verified **native** user-area
backup (not stock):

    dd if=pb626-emmc-user.img of=BT0-uncaged.bin bs=512 skip=16 count=48
    python3 BT0-uncaged/build.py --recover-base BT0-uncaged.bin pb626-spl.bin

Both intermediate and final SHA-256 checks must match. This does not recover
U-Boot source or establish deep resume. No device writes are performed.

Startup LED is cold-path only; FEL/resume do not wait for it. Watchdog
may truncate a resume error code. Host model results are not physical
wake or recovery qualification.
