# PB626 Cortex-A8 differential validation

Use the private hardware-tested 24 KiB BT0 as reference. Configure the Actions repository secret
PB626_REFERENCE_SPL_B64 from the verified binary (base64 without line
breaks, 32768 bytes). The SHA256 is enforced; the secret is not published
in artifacts or logs. Do not publish the historical SPL until its
corresponding source/license status is resolved.

    base64 -w0 BT0-uncaged.bin | gh secret set PB626_REFERENCE_SPL_B64 --repo BlackF1re/pb626-linux

For local use, with Python 3 and the pinned dependencies:

    python -m pip install -r BT0-uncaged/emulator/requirements.txt
    python BT0-uncaged/emulator/validate.py --reference BT0-uncaged.bin --candidates bootloader-stage --report emulation.json --require-reference

The same Unicorn Cortex-A8 engine executes machine code from each eGON image,
starting at address zero for the Menu hook. SRAM, LRADC, GPIO PE8, clock gate
and timer are explicit models. Candidate Menu/FEL decisions and preserved
registers must match the reference. FEL dispatch selects BOOT_DEVICE_BOARD. The
resume consumer exercises AXP209 record reads/writes, CRC/address/geometry,
consume failure and replay, stopping before DRAM clock setup.

The model executes the raw-sector function with the configured user-area offset.
Startup LED functions execute ARM
instructions with exact virtual timer counts, including wraparound and FEL
skip; the resume path decides before cold animation.

The full-boot probe stops at the first unmodelled access. Clock, DRAM, PMIC,
MMC and eMMC boot protocol models are required for end-to-end coverage.
Candidate artifacts upload before emulation for diagnosis. Missing reference
fails differential validation after candidate-only checks.

Startup timer reads advance one edge ≥100 ms after the previous edge. Sparse
polling stretches pulses without skipping them. A native cold handoff completes any outstanding edges
using the timer (up to four 100 ms waits); FEL and retained-DRAM paths
do not wait or touch PE8.

The handoff model advances the timer. The dependency-free Menu interpreter
exercises 5249 cases per binary; reference comparison is mandatory.
