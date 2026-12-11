# A13 frequency/voltage policy

## Origin

One late ELAN/eMMC PB626 Plus, Allwinner A13, AXP209 DCDC2, Linux 7.2 (pin
`facc87117511221bb61410e3f92ad8579697f736`). Stock `script.bin` and
`script0.bin` have identical SHA-256
`6133d6d7d3042d88d0b23b65490cc6a9f134002e0b0176e0dea51e51bdc09bc2`. FEX DVFS
bands (MHz/mV): 432/1000, 576/1100, 624/1200, 864/1300, 912/1350, 1008/1400,
1104/1500 (outside the configured 1008 MHz maximum). FEX minimum is 60 MHz;
stock rcS sets 400 MHz and interactive. The original Linux DTS used six points
(column below).

The native grid retains 18 valid frequencies from 408–1008 MHz and applies
factory upper-bound bands before undervolting.

## Measurements (MHz, mV, seconds)

| MHz | Original DTS | Factory band | SHA #111 | SHA #112 | Lowest PASS | Failed | +25 confirmed | +75 individual | +150 distribution |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 408 | — | 1000 | 0.810 | 0.810 | 875 | 850 | 900 | 950 | 1000 |
| 432 | 1200 | 1000 | 0.770 | 0.770 | 875 | — | 900 | 950 | 1000 |
| 480 | — | 1100 | 0.690 | 0.690 | 900 | 875 | 925 | 975 | 1050 |
| 528 | — | 1100 | 0.630 | 0.630 | 925 | 900 | 950 | 1000 | 1075 |
| 576 | 1200 | 1100 | 0.580 | 0.580 | 975 | 950 | 1000 | 1050 | 1100 |
| 600 | — | 1200 | 0.560 | 0.560 | 975 | — | 1000 | 1050 | 1125 |
| 624 | 1200 | 1200 | 0.530 | 0.540 | 1000 | 975 | 1025 | 1075 | 1150 |
| 648 | — | 1300 | 0.515 | 0.520 | 1000 | — | 1025 | 1075 | 1150 |
| 672 | — | 1300 | 0.500 | 0.500 | 1025 | 1000 | 1050 | 1100 | 1175 |
| 696 | — | 1300 | 0.480 | 0.480 | 1050 | 1025 | 1075 | 1125 | 1200 |
| 720 | — | 1300 | 0.470 | 0.470 | 1050 | — | 1075 | 1125 | 1200 |
| 744 | — | 1300 | 0.450 | 0.450 | 1050 | — | 1075 | 1125 | 1200 |
| 768 | — | 1300 | — | 0.440 | 1075 | 1050 | 1100 | 1150 | 1225 |
| 816 | — | 1300 | 0.410 | 0.410 | 1100 | 1075 | 1125 | 1175 | 1250 |
| 864 | 1300 | 1300 | 0.390 | 0.390 | 1125 | 1100 | 1150 | 1200 | 1275 |
| 912 | 1350 | 1350 | 0.370 | 0.370 | 1175 | 1150 | 1200 | 1250 | 1325 |
| 960 | — | 1400 | 0.355 | 0.360 | 1175 | — | 1200 | 1250 | 1325 |
| 1008 | 1400 | 1400 | 0.340 | 0.340 | 1225 | 1200 | 1250 | 1300 | 1375 |

## Method and results

### Factory-derived baseline

- [#111](https://github.com/BlackF1re/pb626-linux/actions/runs/48537147376) and [#112](https://github.com/BlackF1re/pb626-linux/actions/runs/48553079931):
  two SHA-256 passes over an 8 MiB zero RAM file at each fixed OPP,
  USB power, BusyBox time (0.01 s).
- #111: 34 correct hashes; 768 MHz slow, then transition hung.
  [PLL N-field fix](https://github.com/BlackF1re/pb626-linux/commit/63c13c28af4ba7fc0f795d4b8a61164dae22a146):
  #112 passed 36/36 hashes across all 18 OPPs.
- Native short GNU SHA also passed, but it is not directly comparable.
  Baseline tests the factory-voltage grid, not the factory OS or all
  original six Megi voltages.

### Calibration

[Kit #1](https://github.com/BlackF1re/pb626-linux/actions/runs/48577611968) ·
[Kit #2](https://github.com/BlackF1re/pb626-linux/actions/runs/48588802909)

| Stage | Protocol |
| --- | --- |
| Isolation | MMC-disabled RAM, userspace governor; nominal 408/432 MHz anchor; change inactive OPP in 25 mV steps; verify frequency and rail setpoint |
| Scan | 8 MiB zero SHA (2 or 4 passes), 2 MiB random digest, 3 s checked integer/branch, VFP, NEON and 4 MiB memory, 3 anchor transitions |
| Confirm | Lowest PASS +25 mV; 30 s mixed stress and 12 transitions |
| Failure | Cold FEL restart; timeout alone is not proof of electrical failure |

80 PASS events, 10 HANG labels, 1 kernel fault, 1 hash failure,
1 transport retry; 18/18 confirmations. Six adaptive-floor rows have
no measured lower failure. The original HANG labels include a user-space
segfault followed by loss of response; at 1008 MHz / 1200 mV there were
two timeouts. 1225 mV passed and 1250 mV was confirmed. Journal schema 3
retains the v2 history; v3 uses bracketing and panic_on_oops.

Nominal/candidate SHA times matched at 17/18 points (864 MHz 0.81/0.80 s);
per-OPP rounds and totals in CSV. Mean +25 mV voltage reduction was
179.2 mV versus factory. USB power telemetry is incomplete and affected
by charging.

### Whole-profile +75 qualification

All 18 OPPs simultaneously in MMC-disabled RAM. Stop on first failure;
check kernel health throughout.

| Test | Result |
| --- | --- |
| 8 × 15 s fixed blocks/OPP, both SHA and rail/frequency readback | 144/144 |
| All distinct directed OPP pairs, checked workload/digest | 306/306 |
| 50 × 12 s mixed blocks, 15 deterministic requests each | 750/750 requests |
| 3 s idle / 5 s workload, ondemand 20 ms / 80% / factor 5 | 75/75 cycles |

11,452 checked iterations in 3,263.64 s, 34.1–36.7 °C, no reported
errors. The workload covers selected arithmetic and 4 MiB of RAM,
not every instruction or cell. Rail readback is a programmed setpoint,
not an oscilloscope measurement.

## Selection and limits

The distribution table uses six AXP209 steps above lowest observed PASS, capped
at the factory band; the individual table uses three. This is a conservative
engineering choice relative to the measured reader, not a statistically
established process/voltage/temperature/aging bound. The +150 table is the
default native DTB; +75 remains a lab profile. No overclock, live voltage
service, or changes to recovery/charger OPPs.

The global table has not been independently endurance-tested on other chips.
Native boot, battery, wider temperature range and deep resume with either
reduced-voltage table remain open. No measured battery-life claim.

Equal-weight modeled dynamic CPU power reduction (mean of per-OPP
\(1-(V/V_{factory})^2\)): 8.79% (+150), 19.38% (+75), 26.56% (+25).
This is not measured battery or whole-device power.

[Records and per-OPP results](../../hardware-lab/results/2026-12-10)
· [Reproduce in Hardware Lab](../../hardware-lab/README.md).

Original [calibration report](https://github.com/BlackF1re/pb626-linux/blob/eb0c4b655f70ddcf96072291137770ac724f29e1/experiments/a13-undervolting/2026-12-10/README.md) and
[+25 mV voltage–frequency graph](https://github.com/BlackF1re/pb626-linux/blob/eb0c4b655f70ddcf96072291137770ac724f29e1/experiments/a13-undervolting/2026-12-10/voltage-frequency.svg) are retained
in Git history. The old DT overlays and lab workflow are superseded;
use the current Hardware Lab and native DTS, not those historical instructions.
