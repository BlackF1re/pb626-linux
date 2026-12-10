# A13 undervolting — PB626 Plus, 2026-12-10

One ELAN/eMMC PocketBook 626 Plus (Allwinner A13, AXP209 DCDC2), Linux 7.2, kernel pin `facc87117511221bb61410e3f92ad8579697f736`. Reference: factory-derived native 18-OPP grid and PLL fix, firmware #112. RAM-only UV Lab kits [#1](https://github.com/BlackF1re/pb626-linux/actions/runs/48577611968) (`114b2c1`) and [#2](https://github.com/BlackF1re/pb626-linux/actions/runs/48588802909) (`4e0b945`); both MMC controllers disabled, nominal 408/432 MHz anchors, frequency and programmed rail readback.

**Method:** 25 mV steps, adaptive lower bound and (v3) bracketing. Each scan: SHA-256 of 8 MiB zero buffer (4 passes in v2, 2 in v3), 2 MiB random buffer digest, 3 s verified integer/branch, NEON, VFP and 4 MiB memory stress, 3 anchor transitions. Each candidate: 30 s mixed stress and 12 transitions; candidate = lowest passing point +25 mV. v3 enables panic_on_oops and records errors. Cold FEL restart after failure; timeout alone not proof of instability. An adaptive-floor row has no measured lower failure at that frequency.

**Results:** 18/18 short confirmations, 80 PASS events, 10 HANG labels, 1 KERNEL_FAIL, 1 HASH_FAIL, 1 retry request. HANG includes a user-process segfault followed by loss of response; not all labels establish complete kernel hang. At 1008 MHz / 1200 mV two timeouts; 1225 mV passed, 1250 mV confirmed. Equal nominal/candidate SHA time at 17/18 points; 864 MHz 0.81 → 0.80 s. Mean voltage reduction 179.2 mV; mean calculated dynamic CPU power reduction 26.56% (unweighted per-OPP V² ratio, not measured battery power). Power telemetry is incomplete and affected by charging.

- `pb626-uv-v2.json`: original authoritative journal (schema 3, migrated from v2).
- `pb626-uv-v2.csv`: original summary, in MHz/mV.
- `pb626-uv-v2.log`: original console log (including serial control characters).
- `opp-25mv.dtso`: experimental Linux Device Tree overlay, confirmed candidates, kHz/µV.
- `SHA256SUMS`: original upload checksums.
- `voltage-frequency.svg`: graph generated from the original CSV.

## Use the profile offline

Requires Linux `device-tree-compiler` tools. The existing kernel uses OPP-v1 `operating-points`. The overlay replaces that property and lowers only DCDC2's regulator minimum from 1000000 to 900000 µV. Use the #112-compatible native DTB, with the fixed PLL, not a stock six-point DTB. No change to the default build, recovery, charger or other rails.

From this directory, with the unmodified native DTB copied here:

```sh
set -eu
base=pb626-elan-emmc-native.dtb
out=pb626-elan-emmc-native-uv25.dtb
rail=/soc/i2c@1c2ac00/pmic@34/regulators/dcdc2
test ! -e "$out"
fdtget "$base" /chosen pb626,emmc-root >/dev/null
if fdtget "$base" /chosen pb626,emmc-backup >/dev/null 2>&1; then exit 1; fi
test "$(fdtget -t u "$base" /cpus/cpu@0 operating-points)" = "1008000 1400000 960000 1400000 912000 1350000 864000 1300000 816000 1300000 768000 1300000 744000 1300000 720000 1300000 696000 1300000 672000 1300000 648000 1300000 624000 1200000 600000 1200000 576000 1100000 528000 1100000 480000 1100000 432000 1000000 408000 1000000"
test "$(fdtget -t s "$base" "$rail" regulator-name)" = vdd-cpu
test "$(fdtget -t x "$base" /cpus/cpu@0 cpu-supply)" = "$(fdtget -t x "$base" "$rail" phandle)"
test "$(fdtget -t u "$base" "$rail" regulator-min-microvolt)" = 1000000
test "$(fdtget -t u "$base" "$rail" regulator-max-microvolt)" = 1400000
dtc -@ -I dts -O dtb -o opp-25mv.dtbo opp-25mv.dtso
fdtoverlay -i "$base" -o "$out" opp-25mv.dtbo
test "$(fdtget -t u "$out" /cpus/cpu@0 operating-points)" = "1008000 1250000 960000 1200000 912000 1200000 864000 1150000 816000 1125000 768000 1100000 744000 1075000 720000 1075000 696000 1075000 672000 1050000 648000 1025000 624000 1025000 600000 1000000 576000 1000000 528000 950000 480000 925000 432000 900000 408000 900000"
test "$(fdtget -t u "$out" "$rail" regulator-min-microvolt)" = 900000
test "$(fdtget -t u "$out" "$rail" regulator-max-microvolt)" = 1400000
```

**Not a qualified daily-use profile.** Individual silicon only; 30 s tests do not cover all OPP-to-OPP transitions, temperature, real workloads, battery or suspend/resume. Validate the complete table in RAM with storage disabled before using on native eMMC. Keep a known-good DTB and cold FEL recovery. The overlay is not a live overlay and does not flash anything. The normal build's exact nominal OPP assertion is intentionally unchanged; for permanent source integration update both native-only fragment and corresponding checks separately. The source overlay has been checked against the journal and pinned DTS paths, but dtc/real-DTB application was not executed in this archive-only change.
