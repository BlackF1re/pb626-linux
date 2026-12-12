# Performance experiments

## Renderer

Both transition representations use release optimization, hardening and 4 KiB
ELF segment layout. The amd64 job measures synthetic CPU preparation time;
armhf runs correctness tests in QEMU and uploads target executables.

Download the armhf artifact, transfer the three test files to a private
temporary directory on the book, make the two test executables executable and
run sh run-epd-bench.sh > results.csv. No access to video0 or output to the
physical panel is needed. Match temperature, governor and workload; compare
medians per pattern and style. Patterns: 0 narrow spans, 1 full repeating,
2 full varied. Styles 0/1/2: scalar/staged/indexed. Compare optical, queue and
ACK latency on the production worker. Test BSS includes fixture buffers.

## Xorg footprint

The default is the Debian Xorg package, 16-bit RGB565,
VideoRam 4096, with GLX and Composite disabled at runtime. Do not install
or substitute these audit builds on a book without checking its exact
armhf module ABI, 16/24-bit compatibility, real input, applications,
sleep/resume and screen updates.

The isolated audit builds the installed source version with O2, Os and
Os/no-glamor-no-GLX-no-XvMC. Measure resident memory and stripped binary size
separately. RENDER, MIT-SHM, DAMAGE, XFIXES, RANDR, XInput, XKB, XTEST, XRes,
DRI2/3 and Composite build support are retained.
The host workload uses two xterms at fixed geometry with identical text,
three repeats per configuration at both root depths.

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

Differences of a few KiB are unstable. Keep VideoRam=4096 for 24-bit compatibility.
Depth 16 saves about 1.61 MiB of host Xorg PSS in this workload.
