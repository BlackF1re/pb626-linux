# Charger-only boot (experimental)

## Policy

The AXP209 register 00H bit 0 reports ACIN/VBUS startup; bits 7/5
report live presence ([datasheet §10.1](https://dl.linux-sunxi.org/AXP/AXP209_Datasheet_v1.0en.pdf)).
The patch captures the startup bit before MFD children probe, exposing
read-only `pb626_boot_source` and `pb626_external_present`.
A nonexternal startup is not necessarily a power-key press.

| Condition | Behavior |
| --- | --- |
| Default, read failure or unqualified | Normal multi-user boot |
| Qualified external startup | `pb626-charge.target`; no desktop/iwd/USB gadget |
| New PEK press | Normal target in the same boot |
| Absent ACIN and VBUS, two samples ≥1 s apart | Final recheck, then normal poweroff |
| PMIC/PEK/render setup failure | Normal boot |

Enable only after physical acceptance using `/etc/pb626/charge-qualified`.
Remove it or use kernel parameter `pb626.charge=off` to disable.
Normal reboot uses a one-use normal-next-boot marker.
This is a systemd target, not suspend-to-RAM; kernel discovery may load
drivers. No change to charger current/voltage, BT0, FEL or recovery DTB.

## Display and operation

The binary 758×1024 battery uses the same 9× Kaarne body/terminal
proportions. Unknown SOC shows --%, not 100%. Update on integer SOC
change via power_supply notifications plus 15 s fallback.

First and every tenth changed percentage: full quality; otherwise
GL16. Partial render failure retries full quality. The poweroff service
renders the configured PGM or white; render failure must not delay
critical shutdown. Reconnect cancels pending unplug shutdown.

## Verify

```sh
sudo /usr/libexec/pb626-charge probe
```

Record latched source, live presence, SOC and PEK availability.
The host and ARM transition tests check overrides, 0–100/unknown
SOC, debounce, PMIC errors and fresh/repeated PEK events.

Physical tests: cold button/USB/wall-adapter boot, cable-present key
boot, unplug/reconnect, brownout, reboot while plugged, Menu/FEL,
key takeover and actual charging/current. Verify whether the PMIC
powers on from input insertion at all; Linux cannot change behavior
while fully off. Do not qualify from register documentation alone.
