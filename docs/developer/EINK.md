# E Ink hardware, waveform and renderer reference

## Basis and boundary

Hardware: PocketBook 626 Plus (ELAN eKTF2227, Samsung 8WPD3R eMMC, A13,
ED060XD4 758×1024 16 levels, TPS65185). Reference firmware archive provided
by the owner, version 5.20.1157, `boot/default.wbf` SHA-256
`bc3e0338e3b537dfb69470727cae0bbba3e10aa62f82cc1a47fd7737447cc05f`.
The target Megi/Arnavion kernel is pinned at
`facc87117511221bb61410e3f92ad8579697f736`.

Do not copy vendor `epdc.ko` (Linux 3.0.8) into modern kernel or modify its
factory voltage or VCOM values. The full factory driver requires more
reverse engineering to reproduce advanced optical filters.

## Verified inventory

| Facility | Factory | Current Megi + userspace | Decision |
| --- | --- | --- | --- |
| Waveform decode | INIT, DU, GC16, GL16, A2, DU4 | all six decoded in `pb626-epd.c` | validate each transition |
| Temperature intervals | stock 14 | exact WBF 14 intervals | retain |
| DMA-driven frames / IRQ | stock EPDC LUT engine | Megi V4L2 vb2+DMA+TCON IRQ | retain |
| Region damage | factory rectangles | XDamage, 32×32 dirty tiles and per-pixel mask | retain, benchmark |
| Contrast/dither | NEON grayscale + diffusion variants | Rec.709 LUT + fixed Bayer/blue-noise | retain perceptual quality |
| Motion vs idle | factory multiple update APIs | DU then GL16, sparse GC16 after idle | retain |
| Ghosting | stock HQ/shadow LUT filters, not fully characterized | per-pixel transition count + same-level halo | characterize filters |
| Hardware timing | 85 scans/sec nominal | ~84.5 scans/sec measured | retain |
| Memory | stock memory-mapped eMMC SquashFS | native root is on eMMC | avoid larger buffer allocations |

**Kernel scanout:** `drivers/video/fbdev/sun5i-eink.c` uses
`eink_tcon0_irq_handler` for frame-boundary buffer switching, `vb2_buffer_done`,
an ordered workqueue and `EINK_PAUSED` / `EINK_STOPPING` states.

## Factory waveform: 14 temperatures × 6 modes

Factory WBF: 85 scans/s nominal. The full matrix was decoded using the
stock RLE and checksum. Transition capabilities across all 14 intervals:

| Mode | 18–21 °C scans | 38–43 °C scans | Valid transitions |
| --- | ---: | ---: | --- |
| INIT | 145 | 103 | physical initialization |
| DU | 31 | 13 | old 0..15 to 0 or 15, except unchanged |
| GC16 | 59 | 40 | all 256, including same-level |
| GL16 | 59 | 40 | all except 15→15 (no pulses) |
| A2 | 15 | 10 | **only** 0→15, 15→0 |
| DU4 | 35 | 24 | any old 0..15 → **0, 5, 10, 15** except unchanged |

Drive only transitions supported by the current temperature table.

## Current renderer

Persistent worker starts INIT before Xorg; skips duplicate INIT only after
positive ACK. PIN32 with indexed group rendering, eight DMA buffers,
pb626-epd-shm-5; never change pin timing, waveform or VCOM. History and
ghosting counts advance only after completed scanout. Failed operations
recover with RESET, or stop when the worker cannot be reaped.

RGB565 default, optional depth 24, 128-row XShm capture strips with halos,
packed 4-bit levels, packed temperature tables and NEON with scalar tails.
XDamage tracks dirty tiles; bounded 24 ms coalescing and at most one recapture
preserve progress. Exact-first selects the fastest eligible uniform waveform
only if every changed target is exact; otherwise use GL16/GC16. Default DU; A2
only binary endpoints; DU4 only 0/5/10/15.

Temperature-specific eligibility is authoritative. Local GC16 scrub is
mandatory when the per-pixel transition budget saturates; optional white halos
must never suppress it. Combine due local cleaning with settle where
eligible. Manual RESET and sleep keep their full sequences.

Settings offers balanced/photo/mono profiles; mono thresholds luminance at 128.
Other profiles, lock and shutdown art retain grayscale. `PB626_EPD_APPROX_PREVIEW=1`
enables approximate previews with an 850 ms unresolved-gray bound.
Measure ACK/scan latency and optical ghosting separately.

## Optional experiments

| Root-owned marker | Additional setting | Purpose |
| --- | --- | --- |
| /etc/pb626/ddx-shared-qualified | managed desktop | Private Xorg dummy shared framebuffer, ordinary driver fallback |
| /etc/pb626/halo-filter-qualified | PB626_EPD_HALO_FILTER=hq or shadow | Optional same-level white halos only |
| /etc/pb626/mixed-waveform-qualified | PB626_EPD_MIXED=1 | Simultaneous eligible transition waveforms with neutral tails |
| /etc/pb626/dma-release-qualified | restart desktop | Free idle DMA queue after STREAMOFF; lazy full reallocation |

Enable after separate physical testing. Shared DDX uses read-only validated mapping
and bounded server grabs. Halo adaptations use vendor HQ 0x47e8 and Shadow 0x48b8.
Mixed mode preserves exact signal order and excludes INIT, RESET, sleep and scrub; optical/electrical coupling awaits
measurement. DMA release retains the eight-buffer queue size and waveform.

Compare equal content, temperature, power, waveform and visual depth.
See [factory update evidence](../research/FACTORY-EINK.md),
[diagnostics](../../diagnostics/README.md) and [qualification](QUALIFICATION.md).
