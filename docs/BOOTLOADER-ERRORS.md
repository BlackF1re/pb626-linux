# Uncaged SPL LED error codes

The active-low PE8 LED reports decimal numbers in International Morse,
not letters. Source: BT0-uncaged/led-morse.h and pb626-led.c.
Dot = 200 ms on, dash = 600 ms on, internal gap = 200 ms,
digit gap = 600 ms, repeat gap = 1400 ms. The two initial 100 ms
pulses followed by steady light are ordinary cold boot, not an error.

| Code | Morse (digits separated by space) | Error class |
| --- | --- | --- |
| 1 | .---- | MBUS initialization |
| 2 | ..--- | DRAM initialization timeout |
| 3 | ...-- | DRAM initialization failed (also invalid-code fallback) |
| 4 | ....- | SPL initialization, reserved |
| 5 | ..... | MMC device discovery |
| 6 | -.... | MMC initialization |
| 7 | --... | MMC partition, reserved |
| 8 | ---.. | Raw kernel image header read |
| 9 | ----. | Image header validation / CRC |
| 10 | .---- ----- | Image payload read |
| 11 | .---- .---- | Image payload CRC |
| 12 | .---- ..--- | Retained DRAM restoration |
| 13 | .---- ...-- | Invalid CPU resume state / unexpected return |

Codes 4 and 7 are reserved; code 1 is a defined class, not proof of
a currently reachable caller. Codes 12–13 may be truncated by the
watchdog; consult pb626-resume-status after reboot. A generic DRAM
helper timeout may emit 2 during resume. No light is not a diagnosis.
Record several cycles if possible. Use independent Menu/FEL recovery
and a verified backup before changing boot sectors.
See [resume contract](../BT0-uncaged/RESUME.md).
