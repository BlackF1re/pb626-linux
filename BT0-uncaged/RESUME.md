# Suspend-to-RAM bootloader contract

The normal firmware contains a source-built resume-aware SPL paired with
the Megi A13 kernel and matching modules. The historical hash-qualified
BT0 remains a cold-path comparison and recovery reference, not a
substitute for the resume SPL. Independent SD recovery did not work on
the observed late ELAN/eMMC unit.

The matching kernel saves RTC GP0 (DRAM ZQ), GP1 (physical cpu_resume),
GP2 (SUSP magic) and GP3 (DCR), enters DRAM self-refresh, retains pads
and asks AXP209 to cut SoC rails. The SPL must not run cold DRAM
initialization on a retained image.

## Implementation and constraints

- The early Menu/LRADC hook and FEL dispatch take priority over resume.
- Retained pads, RTC magic and the exact observed 256 MiB single-rank
  x16 DDR3 geometry are required; the saved physical address must be
  aligned and in the expected range.
- Restore controller state without DDR reset or RAM sizing; run DQS
  training, whose first 64 bytes are saved by Linux, then jump to
  cpu_resume with MMU and D-cache off. The rescue watchdog protects
  the handoff; the kernel restores saved registers.
- Cold boot, raw MMC2 uImage loading and FEL must remain intact.

The pinned historical Megi U-Boot configuration and board DRAM helper
are documented in SOURCE.md. The current source preparation is in
prepare-source-resume.py. The independent bootloader model exercises
Menu/FEL, raw sector and LED behavior against the reference binary.
The actual SRAM suspend routine is tested under a limited MMIO model.
Neither model can establish physical retention or the wake rail sequence.

## Hardware acceptance

Verify cold boot, repeated Menu/FEL recovery, wake by power button,
retained memory signatures, eMMC integrity and repeated wake under
memory pressure. Check loss of power, stale resume metadata, watchdog
recovery and peripheral restoration. Use the exact same-run kernel/SPL
pair; do not mix legacy bootloaders with the suspend-enabled firmware.
Only set the systemd suspend qualification marker after physical tests.

## Resume failure diagnostics

The debug candidate records the last resume decision in RTC GP4
(address 0x01c20d30). GP0..GP3 remain unchanged and retain the Linux
handoff ABI. The diagnostic word has tag 0x50425200 in its high 24 bits
and a reason code in its low byte. It is not a resume-success certificate:
code 14 means only that the SPL reached the physical cpu_resume handoff.

After a cold fallback, read the register with:

    sudo python3 BT0-uncaged/read-resume-diagnostic.py

Codes:
- 1: resume magic observed
- 2–7: SPL header or saved metadata rejected
- 8: retained DRAM pad flag was absent; cold boot selected
- 9: pad retention confirmed
- 10–12: DRAM restore/DQS training progress or failure
- 13: invalid CPU state
- 14: SPL reached cpu_resume
- 15: cpu_resume unexpectedly returned

The reader opens /dev/mem read-only. A missing marker can mean that the
kernel never armed the magic, the RTC diagnostic register is inaccessible,
or the current SPL predates this instrumentation. GP4 is diagnostic-only;
do not repurpose GP0..GP3 or treat this candidate as hardware-qualified.

The existing CI report exercises the cold Menu/FEL path, not the retained
DRAM/PMIC transition. The diagnostic build is intended to identify the
first failed resume gate on the physical board. It does not change the
DRAM recovery sequence and is not permission to flash without a verified
full backup and an independently tested recovery route.
