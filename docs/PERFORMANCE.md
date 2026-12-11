# Performance experiments (not release inputs)

## Renderer

The experiment builds both transition representations using the release
optimization and hardening flags, including the 4 KiB ELF segment layout.
Every test runs in both builds. The amd64 job additionally measures
synthetic CPU preparation time. The armhf job runs exact tests in QEMU
and uploads the executables for the actual book, not emulated timings.

Download the armhf artifact, transfer the three test files to a private
temporary directory on the book, make the two test executables executable and
run sh run-epd-bench.sh > results.csv. No access to video0 or output to the
physical panel is needed. This is a CPU load, so match temperature, governor
and other workload. Compare medians per pattern and render style.

Pattern 0 is narrow spans, 1 full repeating patterns, 2 full varied
transitions. Styles 0/1/2 are scalar/staged/indexed. Compare these results with
actual optical, queue and ACK latency tests on the production worker. The
executable test BSS includes fixture buffers; it is not the worker PSS.

## Xorg footprint

The book's default remains the Debian Xorg package, 16-bit RGB565,
VideoRam 4096, with GLX and Composite disabled at runtime. Do not install
or substitute these audit builds on a book without checking its exact
armhf module ABI, 16/24-bit compatibility, real input, applications,
sleep/resume and screen updates.

The isolated Debian audit compiles the exact installed source version with
independent O2, Os, and Os/no-glamor-no-GLX-no-XvMC profiles. These are
autotools comparison builds, not Debian package replacements. Report actual
resident memory and stripped binary size separately. The experiment retains
RENDER, MIT-SHM, DAMAGE, XFIXES, RANDR, XInput, XKB, XTEST, XRes, DRI2/3 and
Composite build support.

The host workload opens two xterms at fixed geometry with identical text; three
repeats per configuration and both root depths. QEMU timing or x86-64 PSS must
not be interpreted as Cortex-A8 measurements.

Local preflight, Debian amd64 Xorg 2:21.1.16-1.3+deb13u1, stock dummy
1:0.4.0-1, medians of three independent runs (KiB):

| Depth | VideoRam | Idle PSS | Two xterms PSS |
|---|---:|---:|---:|
| 16 | 4096 | 7831 | 8203 |
| 16 | 3200 | 7827 | 8199 |
| 16 | 3072 | 7831 | 8203 |
| 24 | 4096 | 9479 | 9859 |
| 24 | 3200 | 9479 | 9855 |
| 24 | 3072 | 9479 | 9859 |

The differences of a few KiB are not stable. Do not reduce VideoRam
solely on this basis; keep the 24-bit compatibility budget. The 16-bit
default already saves about 1.61 MiB of host Xorg PSS in this workload.
