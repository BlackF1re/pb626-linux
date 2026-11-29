# Hardware acceptance

Software/build tests are not physical qualification. Keep the known-good
loader, verified same-CID full backup, original WBF/VCOM and independent
Menu/FEL RAM recovery. A failed SD recovery is not a fallback.

1. Run installer RecoveryTest and Preflight. Confirm identity, CID,
   region sizes, EXT_CSD, read-only/unmounted storage and RAM transport.
   Verify cold boot and cold Menu/FEL repeatedly after installation.
2. Record pb626-diagnostics --output baseline.txt --interval 60 --bench
   and pb626-profile-memory. Measure battery draw unplugged at matched
   temperature/brightness/charge/workload; USB meter for plugged charge.
3. Verify touch/keys, frontlight range, LED, shutdown art, reboot, USB
   login and low-battery policy. Check pb626-charge probe, cable
   insertion/removal, button takeover and unknown battery telemetry
   before qualifying charge-only boot.
4. Follow [suspend tests](SUSPEND.md), including exact same-boot DRAM
   retention, failed transitions, watchdog behavior and recovery.
5. Verify RTC interfaces/time ([RTC](RTC.md)); do not claim alarm wake.
   Test Wi-Fi scan, reconnect and long TCP transfer, USB reconnect,
   DHCP/DNS/NAT and ACM in [tether mode](USB-TETHERING.md).
6. Compare all six E Ink modes, text, scrolling and grayscale with
   equal WBF/temperature. Measure scan timing, PSS and optical ghosting.
   Test default first, then shared DDX, halo, mixed waveforms, DMA
   release and Lima individually; remove failed experiment markers.
7. Test experimental MMC0 only with a backed-up disposable SD card;
   identify the host before write/readback. SD I/O is not proof of SD boot.

Preserve logs privately. Do not enable any qualification marker based on
CI or enumeration alone. See [diagnostics](../diagnostics/README.md).
