# PB626 Linux cleanup and reliability plan

Baseline: 91e1eb37b2b5f5165c21a5048fe7ed8227ebe884, the successful qualification build containing PR #36.
This is a staged, behavior-preserving cleanup. Main stays at the qualified
baseline until owner review. Separate logical commits and CI results make
regressions bisectable. No new resident daemon, no weakening of authentication,
storage checks, critical battery protection or independent FEL recovery.
Do not trade verified electrical behavior for fewer lines.

The detailed, color-coded current checklist is maintained in [CLEANUP-STATUS.md](CLEANUP-STATUS.md).
This file retains the roadmap and checkpoint evidence.

## Completion register

[x] Merge all existing branch histories without a force push. Preserve qualified
    firmware and record its exact commit.
[~] 1. Retired code and configuration (removals and source inventory complete; final documentation/payload gate pending)
    - Remove obsolete Taku GTK3 style and live patch installer; preserve GTK
      toolkit defaults and user files. Remove unused pre-iwd networking script
      and uninstalled duplicate xterm launcher.
    - Install scripts with correct source shebang; no build-time substitutions.
    - Remove stale build branch filters, legacy Alpine cache entries and unrelated
      remote branch enumeration. Keep explicit/manual build requests.
    - Remove the unused alternate Matchbox theme generator and its CI checks.
      Keep the actual shipped PB626 window-manager theme. Check every deletion
      by reference search, package payload and CI, not file age.
    - Correct SSH, bypass, session visual, journal and qualification docs.
      Investigate whether shutdown image support was actually lost before
      changing behavior. Preserve recorded evidence and private-data ignores.
[~] 2. One source of truth for Kaarne (shared preparation, final patch and shared HID keyboard implemented; upstream extraction explicitly deferred by owner)
    - Single preparation script used by CI and the firmware build, including
      docks test patch, exact pinned upstream and all overlays in original order.
    - Compare assembled source trees byte-for-byte with the qualified build
      procedure (excluding test-only metadata and .git). Consolidate intermediate
      patches and the three text-rewrite scripts into final source changes.
    - Upstream extraction of generic UI/input/network behavior is deferred.
      Maintain the current pinned source, consolidated patch and direct
      overlays; continue PB626-specific fixes and tests in this repository.
      No upstream/main push or migration without separate approval.
    - Replace copied HID keyboard with shared UI/layout and distinct output
      backends; retain standalone HID functionality and ordinary OSK.
[~] 3. Device operations and telemetry (source cleanup complete; new lock fixture and physical qualification pending)
    - Inventory all control callers and privilege allowlists; consolidate legacy
      suspend/suspend-idle and current sleep paths without changing gates.
    - Replace duplicate button-action wrappers with one validated dispatcher and
      stable action IDs, preserving user bindings and root command allowlists.
    - Separate resource locks, define lock order for power/sleep/light and
      network/USB; test concurrency and timeout behavior. No arbitrary commands.
    - Share battery sample schema/parser, explicitly distinguish SOC vs current
      freshness across sleep. Distinguish new sample/no-op/transient failure/
      absent battery. Keep raw PMIC critical shutdown independent.
    - Test counter reset, capacity change, power transition, reboot, absent
      battery and stale/failed samples; do not fake battery isolation.
[~] 4. Network and USB (live link snapshot and independent probe implemented; USB hardware qualification pending)
    - One session connection snapshot with radio, interface, BSSID, actual RSSI
      freshness and connectivity state; no dependence on open settings page.
    - Separate internet probes from signal acquisition; remove duplicate stale
      scan values and magic job numbers, use named operation kinds and deadlines.
    - Preserve iwd off/monitor semantics, user-initiated scan, SSH access policy,
      captive portal and connectivity hysteresis. Avoid extra polling/daemon.
    - Validate USB state machine across Console/Charge/MTP/HID/Tethering, boot,
      unplug/replug and sleep. Investigate MUSB disconnects with logs; do not
      claim the previous recovery fix solved the electrical/controller cause.
[~] 5. Input and interface (keyboard sharing/manual lifetime, gesture/touch caches and quick/status changes implemented; storage, geometry and physical gesture tests pending)
    - Explicit keyboard ownership/modes; manual lifetime independent of
      accessibility; verify Dillo, NEdit, xterm, GTK and modal settings.
    - Two-contact gesture interpretation is separated from HID reports and
      tested without USB I/O. Record real XI2/HID contact sequences; finish
      relative motion separation and investigate jerks/two-finger scrolling.
    - Cache gesture config and touch state with correct invalidation on changes
      and resume. Driver must still restore touch after system sleep.
    - Derive quick-button visual state and invalidation from per-cell model;
      no fake enabled state. Test actual updated pixel regions.
    - Measure and draw identical glyphs (including frontlight); cache bounds,
      unify battery geometry and Wi-Fi masks; preserve dynamic bolt centering,
      hidden-slot removal, outline unknown states and mono theme.
    - Direct storage operations rather than hidden selection/apply fields.
      Labels and mount state use one lsblk snapshot. Direct action dispatch no
      longer edits device/operation drafts; the installed-backend fixture is
      a firmware qualification gate. Keep root validation,
      mount identity, flush/unmount and error reporting.
[~] 6. E Ink, graphical session and experiments (Xorg input configuration simplified; rotated damage capture, local gauge initialization and dead scheduling state addressed; physical qualification pending)
    - Keep X11 bridge/renderer separation. Inventory queue depths, packed
      transitions, capture strips, depths, shared DDX, waveform/halo profiles
      and DMA release. Select production defaults only after hardware evidence;
      do not remove user-selectable functions. Isolate developer experiments.
    - Clarify frame ACK, dirty/pending/confirmed scanout and failure recovery;
      validate rollback and TPS65185 diagnostics, no voltage/timing guesses.
    - One managed startup path and explicit manual diagnostic path, preserve
      privilege split, fallback buttons and other DE compatibility.
[~] 7. Kernel, DT, SPL and recovery (software consolidation and installer protocol review complete; pstore feasibility and physical acceptance pending)
    - Consolidate ELAN binding and profile-specific MMC declarations into final
      board description; compare all effective DTBs (properties/phandles,
      addresses, GPIO, regulators) and verify variants.
    - Consolidate overlapping suspend patches into thematic final diffs. Five
      PM/SRAM patches now form one byte-equivalent final source diff; retain
      independent peripheral/diagnostic patches. Verify compiled configuration,
      ABI and bootloader resume contract in firmware CI and on hardware.
    - Separate unqualified Lima/SPI modules only if equivalent opt-in access
      and no lost support. Preserve diagnostic kernel features pending failure
      analysis. No unsafe watchdog enabling; qualify suspend/abort/reset.
    - Host installer, Windows verification and image builder now share the
      board layout manifest. Recovery keeps independent expected geometry and
      live CID/geometry checks; transfer bounds derive from its checked size.
      Remaining standalone tools and protocol constants need review.
    - Share FEL source preparation for Linux/Windows; keep independent serial
      and TCP recovery, verified backup/restore, CRC/SHA and calibration.
      Isolate old Recovery class after checking actual callers and fixtures.
[~] 8. Build, diagnostics, tests and docs (ordered kernel inputs and shared Kaarne preparation implemented; remaining items pending)
    - One ordered manifest per upstream source, same inputs for application,
      provenance and cache keys. Preserve native/kernel/DT/base cache isolation.
      Split rootfs script into logical preparation/build/package/configuration/
      validation stages only where duplication or testability warrants it.
    - Inventory diagnostics and consolidate common proc/sysfs collection;
      preserve suspend and SPL recovery evidence. Move heavy benchmarks to
      development tools. Keep opt-in persistent soak until root cause is known.
    - Replace brittle grep-only tests with graph/behavior tests where possible;
      retain safety assertions. Verify actual installed unit graph, image
      payload, real X11 renderer/dirty regions, XI2 trace replay, battery
      failure sequences, USB mode transitions and recovery fixtures.
    - Reconcile documentation (BOOT, SPL README, RELIABILITY, power, session
      visuals, issue template); separate current qualification matrix from
      historical evidence by exact revision. No unqualified feature claims.
[ ] 9. Hardware qualification and outstanding defects
    - Overnight same-workload soak; establish first failing component. Verify
      watchdog state/reset and pstore feasibility with explicit reserved memory
      and bootloader contract. Keep deep sleep safe.
    - MUSB errors and TPS65185 six-rail timeout need physical evidence; qualify
      recovery rather than treating bounded retries as a root-cause fix.
    - Confirm ordinary poweroff/reboot and microSD/ext4 state; distinguish
      forced reset from actual shutdown regression.
    - Investigate true battery disconnection only if PMIC/board supports it.
    - Retest previous regressions (refresh, gesture navigation/selection,
      keyboard, HID, status spacing, Wi-Fi boot and internet warning).
    - Full ARM build, exact artifact checks, boot and functional acceptance on
      target reader before main merge. Mark individual items done only with
      evidence. Retain unresolved hardware issues explicitly.

Each stage must preserve public settings/config formats and existing feature
coverage. Before accepting cleanup, compare full firmware package manifests,
effective DTs and behavior against the baseline. Record actual checks and
limitations in the PR; do not claim hardware fixes based on host CI alone.

## Initial cleanup implementation

- Removed four unreferenced/retired files and their install/test references.
  Removed a network-dependent debug command from SPL building.
- Source interpreter declarations now match the installed commands.
- Shared Kaarne preparation is generated from the previous production sequence
  with no change of patch order or content. Host CI now includes docks-test
  and tests the battery after all source transformations. Full tree equivalence
  and full firmware validation remain gates, not assumed successes.
- Explicit request marker remains the build trigger on branches; manual
  dispatch is unchanged. Old branch names are no longer hard-coded.

## Kaarne consolidation evidence

The old preparation at c386e0a183ed66f0956f6273da9c696ee81e084b and the final
patch plus unchanged direct overlays produced the same Git tree:
`3076e8f90491bb7359c555deccf4f370c3d2f716`. The migration export ran in
[GitHub Actions 47801474896](https://github.com/BlackF1re/pb626-linux/actions/runs/47801474896).
The exported patch SHA256 is `6d40495a4c4eb5ce9029d3dbc259df7a76d0ba3267a55345c0d03262d8dbc89f`.
Intermediate patch generations, three text-rewrite scripts and their temporary
source fragments are no longer required. Device-specific sources and fixtures
remain editable in display/kaarne and display/hid. The HID keyboard still has a
separate implementation in the patch; that duplication is a separate refactor.

## Ordered kernel inputs

One manifest (`scripts/kernel-patches.list`) now drives the production patch
order, the complete host CI patch application, provenance and all three kernel
cache keys. The pinned revision is read from `scripts/kernel-revision`.
The old 18-patch order is unchanged; no kernel driver code was modified.
The host renderer fixture now uses the UAPI after patch application.

## Shared FEL source preparation

The Linux FEL host build, Windows host build and source SPL kit use the same
pinned and hash-verified source preparation. Archive vs checkout mode retains
the existing caller-specific version/build policy. All three relevant cache
keys include the helper and pin. Standalone laboratory FEL verification retains
its independent expected revision and input checks.

## Physical button dispatcher

All fourteen previously installed single-command wrappers have been removed.
The existing validated catalog and explicit dispatcher map the same action IDs
to exactly the old arguments. No public action identifiers or user bindings
change. Tests exercise every mapping, reject extra arguments and retain the
existing unknown-ID and privileged-operation rejection checks.

## Battery telemetry contract

A single `pb626-battery-sample.h` defines the ten-field wire format, strict
numeric parsing and age checks for the policy writer, shell gauge and settings
ETA. SOC age is awake time; ETA age includes suspend. Existing sample format,
rounding, checkpointing and independent raw-PMIC guard are preserved. The
writer distinguishes update, deliberate deferral, read/publish failure and
absent battery; transient failure preserves the old sample but now reports
failure. Tests exercise malformed data, future timestamps, awake/boot age,
rate/capacity change, counter reset, transient failure and battery removal.

## Independent network lock

Wi-Fi profile, mode and radio operations use `wifi.lock` rather than the board
settings lock. Wi-Fi off and mode switching additionally serialize with the
existing USB-mode lease (Wi-Fi -> USB; never the reverse). This avoids a
long iwd operation blocking battery and frontlight updates and prevents a
concurrent USB tether transition during Wi-Fi mode/off. Storage/USB and sleep
lock semantics otherwise stay unchanged. Tests hold each resource lock while
exercising an independent operation and reject a concurrent USB mode change.
Remaining power/sleep/light lock review is not complete.

## Second cleanup qualification checkpoint

- Initial cleanup full firmware: [47796449060](https://github.com/BlackF1re/pb626-linux/actions/runs/47796449060) succeeded.
- Exact Kaarne migration and host CI: 47801474896, 47801919652 succeeded.
- Ordered kernel inputs: CI 47802455561 succeeded.
- FEL preparation: CI 47802612588 and Recovery 47802612635 succeeded.
- Button dispatcher: CI 47802986429 and Recovery 47802986212 succeeded.
- Battery telemetry: CI 47803523907 and Recovery 47803523826 succeeded.
- Network lock commit dc784fa: CI 47803914332 and Recovery 47803914360 requested; full firmware qualification requested with this checkpoint.

Remaining work stays open in the completion register. In particular, a consolidated
patch is not an upstream Kaarne integration; HID sharing, UI and networking
refactors, sleep/power lock ordering, hardware diagnostics and root-cause
investigation still require their own review. At this historical checkpoint
the developer-only Matchbox theme generator was retained; the owner subsequently
requested its removal.
No hardware test is inferred from a successful CI build.

## Shared keyboard implementation

Normal and USB HID keyboards now compile the same keyboard.c, with separate
output sinks and no system gesture handler or normal keyboard selection in HID.
Manual visibility is independent of delayed pointer and accessibility focus
dismissal. Explicit owner requests replace manual mode. Non-AT-SPI third-party
applications still require native testing; automatic detection is not assumed.

## Live connection and status presentation

The link helper independently samples actual associated iw RSSI and BSSID,
with live WEXT fallback for older drivers. It no longer consumes iwd cached
scan strength or HTTP-probe RSSI. The shell keeps one timestamped reading,
invalidated on association/interface changes and consumed by status and network
settings. HTTP checks retain the existing independent hysteresis and deadlines.
Touch state is sampled on events, resume, explicit action and the existing
status tick, not at every draw. Quick cells paint real enabled state instead
of suppressing legitimate state changes; clipping and per-cell caching remain.
Frontlight bounds and drawing use the same themed asset. Added link parser
fixtures; full native rendering and real radio tests are still required.

## Single sleep transaction

Legacy privileged `suspend`/`suspend-idle` names now normalize to the existing
sleep-now/sleep-idle request path. Both aliases retain explicit vs unattended
semantics, with the same conservative live VBUS and link checks, request
expiry and logind inhibitor handling as desktop requests. Sleep prepare/finish
serialize charge and solar changes using sleep -> settings lock order. Battery
and frontlight retain their common lock because solar policy changes both.
Tests exercise the legacy aliases through actual prepare/finish fixtures.

## Gesture configuration cache

The three gesture consumers share the metadata-validated configuration cache.
Atomic settings replacements and file removal invalidate it; parsing stays in
one function. Fixtures cover replacement and deletion, including equal-size
configuration changes. No new polling service or input behavior change.

## Board description consolidation

The common ELAN fragment declares the existing final eKTF2227 binding, 3.3 V
supply and mode GPIOs directly; the intermediate override is gone. MMC0
remains disabled by the common profile and explicitly enabled only through
the existing native/SD recovery helpers. The firmware build compares all four
sorted, decompiled DTBs against the previously built revision on the same
kernel/configuration. This is a migration gate, not a new hardware policy.

## Third cleanup checkpoint

The preceding full firmware run 47804116407, CI 47804128211 and Recovery
47804128276 completed successfully on 7ccf052acecf39f040d1f69be1ef59c049ff5a44.
The next batch is published together, with one full firmware request:
shared HID/OSK source and manual lifetime, independent link telemetry,
cache and rendering corrections, unified sleep transaction, gesture config
cache, DT consolidation and updated boot/bug-report documentation.
Added manual keyboard and config-replacement tests; the full firmware gate
compares effective DTs to the preceding image. No new hardware qualification
is implied by these changes. Outstanding work includes generic upstream
extraction, actual HID trace replay, direct storage operations, renderer and
session simplification, suspend-patch consolidation, image constants and
installer factoring, diagnostics consolidation, remaining geometry/dirty-region
coverage and all physical root-cause investigations. Preserve the historical
qualification record and opt-in experimental features pending evidence.

## Fourth cleanup checkpoint

The combined third-stage firmware run 47811253323 and CI/Recovery runs
47811261691/47811261766 passed on 5c0b4440b593a110b10460891d26dd300a8aae99.
Four subsequent commits also passed CI and Recovery: ea1468e (47815032724/
47815032798), b367bbf (47815164026/47815164082), 33d25c9 (47815467524/
47815467593), e488ebf (47815835515/47815835558).

- Reuse deterministic gzip output for repeated omitted zero chunks; preserve
  indexed archive bytes and digests, including a short final chunk.
- Check each shell file separately with its intended interpreter.
- Generate the Xorg configuration directly; preserve button/touch detection,
  fallback and the X server/client privilege split.
- Keep the power-policy executable path separate from the CPUFreq loop
  variable. Assert actual restoration calls, not just successful shell exit.
- Consolidate five consecutive PM/SRAM patches (765671a); both resulting files
  match the old sequence on the pinned Linux source, with exact context matching.
  Full firmware qualification is requested for this batch, not yet assumed.

At this checkpoint the alternate theme generator was host-only; it has since
been retired at the owner's request.
The complete cleanup register and physical qualification remain open. No
hardware measurements or local full image build were performed for this batch.

## Fifth cleanup checkpoint

Fourth-stage firmware 47816808002, CI 47816818670 and Recovery 47816818600
passed on d20d94c. The next batch focuses on the existing X11 bridge:

- Logical tile grid and both padding offsets retain partial XDamage capture
  in all four rotations (4d8c0c9). Full-frame startup, rotation-change,
  sleep/wake and manual reset barriers remain unchanged.
- Gauge scrubs initialize only marked IPC tiles (bb6a2e4); the worker and ACK
  already ignore unmarked samples. Reference tests cover overlap, phases and
  partial edge tiles in every orientation.
- Remove the obsolete always-zero layout deadline and skip timing calls when
  capture profiling is disabled (d8159b5). Retain opt-in profiling and frame
  accounting. No scheduling timeout or waveform changes.
- Xvfb can combine multiple GC draws into a bounding rectangle. Correct the
  new test to exercise each small damage event separately and supply explicit
  disjoint XDamage regions for the overflow case (71daf45). The initial CI
  failure was reproduced with local Xvfb; the corrected CI 47821412054 and
  Recovery 47821412129 succeeded. Existing full-frame reference comparisons,
  visual depths and strip-size tests remain enabled.
- Repaint the old fallback pointer bounds when hiding the cursor (9f2e3bc);
  test clipped bounds and the full-region fallback.

Request full firmware qualification for this batch. No measured physical
speedup or new hardware qualification is claimed; the main branch remains
unchanged. The other completion-register items remain open.

## Scope decision after the fifth checkpoint

The owner explicitly deferred upstream Kaarne consolidation and requested
removal of the unused alternate Matchbox theme generator. Keep the shipped
PB626 theme required by the existing WM adapter. Continue cleanup and runtime
optimization in this repository, preserving features, safety checks and recovery.

## Sixth cleanup checkpoint

The fifth-stage full firmware (47822000798), CI (47822008160) and Recovery
(47822008222) succeeded on bf532e6. Upstream consolidation is intentionally
out of scope until the owner reopens it; continue working on the pinned
PB626 integration. This batch includes:

- c290895: remove host-only alternate theme generation and CI checks; package
  the single active PB626 theme explicitly. CI 47827387546 and Recovery
  47827387538 passed.
- 452ca42: scan settings tokens and properties without allocating split
  vectors; read available governors once per CPUFreq policy; shorten gesture
  exception matching. Self-test and gesture fixtures preserve exact matching.
  CI 47827697124 and Recovery 47827697103 passed.
- 654f4c5: derive storage labels and mount state from one lsblk raw snapshot
  per provider device; generic discovery needs only one lsblk invocation.
  Missing metadata disables the operation; provider and fallback writes still
  independently validate the requested device and operation. The backend
  fixture checks process counts, escaped mount names, empty columns, failed
  discovery and rejected operations. CI 47827928696 and Recovery 47827928671
  passed. Direct UI action protocol remains a separate cleanup item.
- 97683da / 4d2aabb: use shell built-in reads for scalar power_supply attributes
  and the solar phase cache; reject incomplete/multi-line samples. The raw
  battery guard retains independent measurement, confirmation and final live
  recheck. A successful live USB online read remains mandatory for unattended
  sleep. CI 47828253896 / 47828336672 and Recovery 47828253907 / 47828336780
  passed; no physical power or suspend validation is implied.
- 887d1af: validate session events only in the installed trusted dispatcher;
  its fixed reader identity, sanitized environment, allowed arguments and
  missing-handler policy remain. The controller-to-dispatcher fixture exercises
  allowed and rejected inputs and verifies the privilege boundary arguments.
  CI 47828762248 and Recovery 47828762355 requested.

Request another full firmware build. Keep main unchanged. Device geometry and
installer factoring, direct storage UI actions, input traces, renderer and
session cleanup, diagnostic consolidation and physical qualification remain
open. No runtime speed or energy savings are claimed without measurement.

## Seventh cleanup checkpoint

CI 47828981542 and Recovery 47828981386 passed on 811a438. Its full
firmware run 47828971024 was still in progress when work continued.

- d910ce5: the host installer, dump tool, Windows verifier and image builder
  share scripts/installer/pb626-layout.json (included in the Windows kit and
  its required-file validation). The host tests pin the exact qualified
  partition layout and sizes. The recovery shell still checks the physical
  media independently; it never authorizes writes using a host-supplied layout.
  Recovery 47830356884 passed; CI 47830356908 requested.
- 9530000: two-contact gesture interpretation produces relative scroll/pinch
  deltas separately from USB report emission. Pure gesture fixtures complement
  existing pipe-based report and timing tests. No thresholds, sensitivity or
  gesture policy changed. CI 47830547139 and Recovery 47830547160 requested.
- 65c4bd7: derive recovery extent count and final size with sector arithmetic
  (no multi-gigabyte shell multiplication), and test the actual last partial
  chunk and invalid lengths against a sparse file-backed disk fixture.

Upstream Kaarne extraction remains deferred. Remaining software work includes
storage action protocol, input replay, renderer and session review, diagnostics,
standalone recovery tools, documentation and installed-system behavior tests.
Physical fault analysis and performance qualification remain open. Do not
infer that a successful build resolves HID jerks or electrical failures.

## Eighth cleanup checkpoint

The seventh firmware run 47830849941, CI 47830860524 and Recovery
47830860506 passed on cf633e2. This batch groups renderer and session
changes, then consolidates focused diagnostics:

- 08dfd0e: separate transition preparation from committing confirmed pixels,
  skip clearing empty spans and avoid profiling-only timing/scans when disabled.
  Both normal and packed transition fixtures exercise sparse preparation,
  same-level scrub, code 256, unmarked tiles and repeat/no-op frames. CI
  47839843801 and Recovery 47839843679 passed. No waveform or electrical
  timing changes; STREAMOFF remains the commit barrier.
- 2ff446d: cache Debian detection, use built-in bounded discovery counters,
  clarify manual/managed bridge ownership and preserve DE exit status.
  Add alternative DE and manual bridge teardown fixtures. Recovery
  47839994914 and CI 47839995065 passed.
- f0ed822 / c824f4a: move focused memory report under pb626-diagnostics
  --memory, preserve the installed and source compatibility entry points,
  share PSS collection with snapshot and test sorted results and vanished
  processes. Reject mixed memory modes. No new daemon or sampling.
  CI 47840200631 / 47840324227 and Recovery 47840200615 / 47840324519 passed.
- Maintain the separate detailed CLEANUP-STATUS.md with explicit red,
  yellow and green markers rather than subjective completion percentages.

Full firmware requested for the combined batch (47840849094 on bdccfff);
physical qualification,
remaining software tasks and deferred upstream Kaarne remain open.

## Ninth cleanup checkpoint

Stage eight full build 47840849094 remained in progress at the last check;
its CI 47840867349 and Recovery 47840866980 succeeded. This stage groups
board scalar reads, asynchronous job naming and direct storage actions:

- 7716a37: replace scalar cat/basename subprocesses for CPUFreq, board LED,
  SD identity and touch control; retain post-write checks and governor rollback.
  CI 47842437821 and Recovery 47842437297 passed.
- 6dda8f3 / 32d3edc / e69e35b: use the current device row and mount state to
  start a storage action directly, without altering hidden device or operation
  drafts. Preserve the validated backend protocol and shared settings job
  bookkeeping, re-read on completion, device identity and unmount safeguards.
  Reject invalid LED data before changing the trigger and empty device paths.
  Intermediate CI 47842594295 failed because the catalog patch lacked context;
  47842828171 and 47843154319 failed because the page definition lacked the
  required empty confirmation strings. Corrected both issues; CI 47843337611
  and Recovery 47843337273 passed on e69e35b.
- 568e723: use named job IDs throughout the catalog, shell and settings view;
  share disposable job classification. Numeric values, slots, deadlines and
  cancellation policy are unchanged. Verified by the same passing CI.
- db0d34c: installed-backend storage fixture exercises both actions with a
  fake provider, blocked requests, unchanged draft and refresh on completion.
  It runs in the existing X11 compiled audit for both orientations. The full
  firmware qualification is needed for this test; no physical media touched.

Update CLEANUP-STATUS.md and request one full firmware build for the combined
batch. Physical qualification, remaining software tasks and upstream Kaarne
extraction remain open. Main is unchanged.

## Tenth cleanup checkpoint

Stage eight firmware request 47840849094 was cancelled by the next
same-branch request (cancel-in-progress). Stage nine CI 47844221538 and
Recovery 47844221505 passed on 2338195; full firmware 47844206940 was still
building Debian rootfs. Do not replace its request while it is running.

- 219d48f: lazily cache themed icon bounds inside each icon cache entry and
  native Wi-Fi bounds by state and sampled size. Replacement and cache clear
  reset themed geometry automatically. No new allocation or timer. CI
  47845818955 and Recovery 47845819572 passed.
- 24ada3e: separate cursor accumulation, frame advancement, signed delta
  accounting and retry restoration from HID endpoint writes; retain pacing,
  sensitivity, acceleration and thresholds. Test 32-bit timestamp wrap,
  positive/negative motion, clamping, retry and acceleration. CI 47845926770
  and Recovery 47845926682 passed, including the existing report tests.
- 876775e: shared Wi-Fi glyph descriptors for bounds and rendering; verify
  every outline mask is a bitwise subset of the corresponding solid mask
  at the same row offset. No change to masks, theme colors or layout.
  CI 47846327636 and Recovery 47846327599 passed.
- 2f95efb: Xvfb pixel-envelope tests for three themes, three sizes, signal
  levels and special states; deterministic alpha cache replacement/missing
  icon fixture in compiled audit. New tests require their own qualification.
- aa51bb1: shared battery vertical geometry for layout, draw, label and
  refresh request; retain the intentional large-gauge proportions. Test
  exact full/half-size coordinates.

Update the status register; defer the next full firmware request until
stage nine finishes rather than cancelling another long-running build.
No upstream Kaarne changes, physical tuning or main merge.

## Eleventh cleanup checkpoint

Stage nine firmware 47844206940 completed successfully, including installed
storage actions in the compiled ARM/X11 audits. Final stage ten CI 47846953008
and Recovery 47846953079 passed on d11a354. Stage ten battery geometry
(aa51bb1) and Wi-Fi pixel bounds (2f95efb) also passed their individual CI.

- 67996ad / 8db22d9: derive standalone recovery and PowerShell image extents
  from sector counts, retaining independent RAM recovery geometry validation.
  Cover final eMMC chunk, out-of-range index, maximum SD sector count and
  existing partial SD operations. CI 47848097647 / 47848254199 and Recovery
  47848097734 / 47848254296 passed.
- c549258: quantize UI and monochrome capture rows immediately, retain the
  contrast rolling window, cache pointer visibility per capture. No-op and
  paused-pointer tests extend reference comparison. CI 47848508246 and
  Recovery 47848508248 passed.
- ded3f21: isolate the legacy Python serial class, preserve its compatibility
  test and include module in the Windows kit. Independent PowerShell serial
  workflow unchanged. CI 47848814894 and Recovery 47848814951 passed.
- 36fa47b: share host payload encoding and exact image iteration; derive boot
  extents from the layout manifest, avoid reading nonexistent backup chunks,
  avoid a second SHA256 for acknowledgement. CI 47849013721 and Recovery
  47849013800 passed.
- 86a6bc5: bounded explicit HID pad trace recording and offline replay through
  production touch/tick/physical functions, reporting hex bytes to stdout only.
  No X/USB for replay, no recording of keyboard input, private exclusive file,
  fixed-layout trace. Recovery 47849646059 and CI 47849646129 passed.
  Physical traces and root-cause investigation remain separate.

Request combined stage 10–11 firmware now that stage nine finished. Do not
claim physical validation from software tests. Main and upstream Kaarne
remain unchanged.

Combined firmware request: 47850139771 on b983cbf.

### Rootfs inventory comparison

The native build emits `DEBIAN-PACKAGES.txt` and
`pb626-rootfs-payload.jsonl.gz`, covered by the stage SHA256SUMS. The latter
lists every rootfs path, type, permission mode, numeric UID/GID and symlink
target in stable sorted JSONL. It does not reread file contents or replace
the archive hash. Generate the same inventory from a verified historical
rootfs tar without unpacking it:

```sh
python3 scripts/rootfs-inventory.py --archive old/pb626-native-rootfs.tar.gz > old.jsonl
gzip -dc new/pb626-rootfs-payload.jsonl.gz > new.jsonl
diff -u old/DEBIAN-PACKAGES.txt new/DEBIAN-PACKAGES.txt
diff -u old.jsonl new.jsonl
```

Review changed paths/modes and packages, not just counts. This does not
prove byte equivalence or physical behavior. Keep the baseline artifact
and compare the actual emitted current artifact before final acceptance.

## Twelfth cleanup checkpoint

- 53f90c6: common USB writer lock and gadget state classification; preserve
  Wi-Fi-before-USB lock order and HID lease. Exercise the 30 controller
  transitions and lock, uplink, startup failures against isolated mocks,
  plus actual gadget mode/resume shell on fake sysfs. CI 47851269461,
  Recovery 47851269733 passed. Physical MUSB faults remain open.
- 5add48f: one Debian package metadata generator with original project
  usr/conffile policy and upstream full-payload policy. Test exact checksums,
  symlinks and spaces; add installed ARM HID replay to the full build.
  CI 47851500373 and Recovery 47851500319 passed.
- a9f7d3d: focused power report and shared field allowlist/collector; privacy
  fixture, standalone option checks, document distinct rescue/probe/
  qualification contracts. CI 47851708605 and Recovery 47851708628 passed.
- 62e0fcc: split qualification evidence from the original 696-row matrix;
  preserve historical text, IDs, table and old evidence anchors. CI
  47851940308 and Recovery 47851940302 passed.
- dd7cc28: stable path and metadata inventory from tree or tar without
  extraction; rootfs artifact includes compressed manifest. Test archive/tree
  equality, hardlinks, symlinks, FIFO and invalid paths. CI 47852260320 (success),
  Recovery 47852260361 (success). Baseline comparison remains
  open until actual new artifact is available.

Full build 47850139771 (stage 10–11, b983cbf) subsequently completed
successfully. This does not qualify the later checkpoint 12 or 13 changes.
No main merge, upstream Kaarne extraction or physical qualification.

## Checkpoint 13 — in progress

- Rootfs inventory: remove redundant per-directory sorting (the final JSONL
  already sorts by path); normalize relative tar path aliases before duplicate
  detection and reject absolute paths before normalization, including `/`.
  dc4c7aa: local Python fixtures, CI 47856043932 and Recovery 47856043236
  passed. Full artifact comparison remains pending.
  No firmware request or changes to main or upstream Kaarne.

- Platform discovery: one catalog pass instead of two awk processes; keep
  ordered operations, optional settings/confirm capability, provider and
  unambiguous touch-state discovery. Local isolated shell fixture passed;
  12de84b: CI 47856290314 and Recovery 47856290523 passed.
  Privileged dispatcher and allowlist unchanged.

- E Ink: synchronize the pending-frame age at capture, successful ACK,
  no-op preparation and pause. A gauge ACK may create pending gray work
  without X damage; reverted damage must not keep an idle DMA blocker.
  Keep dirty tiles, confirmed history, worker protocol and hardware timings
  unchanged. Local standalone age-transition test passed; integrated gauge
  and preview/revert regressions added (f8196ff). CI 47856722219
  (including E Ink renderer job 146759571862) and Recovery 47856722034
  passed. Device validation remains pending.

Request one full firmware build for checkpoints 12–13 via the existing
firmware-build-request marker, after the successful stage 10–11 run.
Keep the payload comparison and installed ARM/HID checks open until the
new artifact is available.

## Checkpoint 14 — in progress

- USB: classify only coherent bound/idle marker and function-link combinations
  (RNDIS + ACM remains valid), distinguish failed UDC reads in bind/unbind/start,
  and do not restore an obsolete ACM binding when idle HID was selected.
  Extend actual-script fixtures for conflicting links and markers, active HID,
  and pending resume in idle HID. CI and real configfs/FunctionFS validation
  pending. No changes to MUSB timing, hardware or service lock order.

- Preserve legacy MTP/tether selection from Charge: successful binding
  clears the old charge-only marker; test real gadget MTP-on/off from
  Charge, including FunctionFS not ready. This is still a regular-file
  fixture, not a real FunctionFS or physical USB test.

- OSK: coalesce XI2 raw release callbacks and cancel obsolete callbacks
  on explicit toggle. Reuse the existing bounded accessibility hit lookup
  for click-to-recover of already focused text fields (no new polling).
  Require a focused accessible in the active X11 client, preserve manual,
  owner, preview, terminal and secure-window boundaries. Extend installed
  ARM GTK fixture with keyboard restart and real xterm click; NEdit/Dillo
  without suitable accessibility semantics still require device investigation.
  Rebuilt only the affected unified-diff sections from the exact pin; verified
  patch context and roundtrip in memory. CI and installed tests pending.

- Historical shutdown artwork investigation completed: bc2c2f5 (2026-11-30)
  replaced the board picker by optional session PGM; 5ef973b (2026-12-01)
  deliberately replaced the provider/PGM path by panel reset, removed the
  event and shortened the service timeout. See SESSION-VISUALS.md. This
  is a pre-baseline policy, not a cleanup regression. No restoration or
  user-image deletion without owner decision and physical qualification.
- Reviewed the diagnostics CLI, full snapshot, focused modes and separate
  FEL/public/qualification interfaces: no additional focused display or
  inspect mode without a concrete consumer; rationale in diagnostics/README.
  Keep existing formats and active tests separate.

- Rootfs comparison: add opt-in SHA256/device-number archive inventory,
  sharing the canonical path/metadata parser. Stream file contents only
  during audit (normal build inventory is unchanged); resolve forward or
  chained hardlinks, reject missing/cyclic targets. Test hashes, normalized
  paths, hardlinks, devices and default metadata equivalence. CI pending.

- Run the existing full keyboard interaction fixture (including the new
  restart/terminal cases) on host CI under an isolated Xvfb, D-Bus and
  Openbox, without replacing installed ARM/Matchbox testing. Test-only
  dependencies do not enter the device image. CI pending.

- Explicit Payload audit workflow: compare two already successful firmware
  runs (request file pins both IDs and SHAs), verify BUILD-COMMIT and stage
  SHA256SUMS, stream both rootfs tars, verify emitted metadata where present,
  report added/removed paths, mode/owner/link/device and regular-file content
  changes, and exact package-line differences. No firmware rebuild or
  production dependencies. First comparison uses the last completed candidate
  b983cbf (47850139771) against qualified 91e1eb3 (47795444494), while
  47857253319 remains active. Reports do not certify hardlink topology,
  ACL/xattrs, physical behavior, or whether each changed path is intentional.
  Connector download of baseline exceeded its 512 MiB cap; audit runs on
  Actions with read-only repository/artifact permissions. CI/audit pending.

- E Ink scheduler: summarize dirty tiles and outstanding cleanup in one
  scan after capture, ACK or no-op preparation; reuse that summary for
  unrelated events and scheduling. A deferred capture updates its pending
  age before retry. Keep full barriers, pixel history and worker protocol
  unchanged. Test two edge tiles, cleanup-only state and age preservation;
  existing gauge/preview/settle tests use the common tile summary. CI pending.

### Checkpoint 14 evidence and intermediate payload review

- Full firmware 47857253319 on b8963fa completed successfully, including
  installed ARM HID replay, icon fixture, rootfs, installer and qualification.
- USB 05cddc6: CI 47858440969 and Recovery 47858441023 succeeded;
  13013dd: CI 47858597699 and Recovery 47858597756 succeeded.
- OSK 744d6a5: CI 47859052300 and Recovery 47859052581 succeeded (compile
  and existing tests). New host interaction test in 91d34b3 caught a
  fixture race at xterm X_SetInputFocus before window mapping; the preceding
  GTK restart/focus cases completed. Wait explicitly for IsViewable in
  27629d9, retain the terminal assertion. New CI 47861484183 pending.
- Hash inventory 4078818: CI 47860175165 and Recovery 47860175151 succeeded.
- Payload audit 47860611144 (artifact 16078676827) succeeded. Verified
  baseline 91e1eb3 against b983cbf: 22878 -> 22863 paths, 0 added,
  15 removed, 0 metadata changes, 40 content changes. All removals are
  the 14 replaced button-action wrappers and obsolete GTK3 CSS. Only
  three project package versions changed; no package names added/removed.
  Content changes are project scripts/binaries, fontconfig caches, dpkg
  bookkeeping and etc/.resolv.conf.systemd-resolved.bak (build-dependent;
  investigate provenance before removing or changing its fallback contract).
  Neither older artifact had an emitted manifest. No conclusion about
  ACL/xattrs or hardlink topology. Repeat audit for b8963fa, which does
  include the emitted inventory, via the existing request marker.
- E Ink a0f458f: renderer job 146774799777 passed, Recovery 47861011794
  passed; overall CI 47861011380 failed at the same terminal fixture race.

- 27629d9: corrected xterm fixture mapping race. Full CI 47861484183,
  Recovery 47861482638 passed. New host OSK fixture reached GTK restart,
  noneditable/manual cases and xterm, reported shown pixmaps=497040,
  hidden=0 bytes. This is Xvfb/Openbox mouse input, not physical XI2 touch
  or installed ARM/Matchbox on the new revision. Dillo/NEdit remain open.
- 47861802808: successful second payload audit, artifact 16079595093,
  baseline 91e1eb3 vs b8963fa. Emitted candidate metadata exactly matches
  archive. Same 15 removals and unchanged metadata/package name set; 42
  file contents changed (two additional project executables pb626-usb and
  desktop-platform compared with the first audit). Resolver backup and
  build-generated caches/bookkeeping distinguished from project code.
- Reviewed the bridge/renderer ACK contract: renderer commits transitions
  only after successful scanout; bridge checks matching command ACK before
  updating previous/gauge phase/ready; failed submit invalidates readiness,
  restarts worker and requests full reset. Combined with f8196ff/a0f458f
  summary and age regression tests, software contract checked; physical
  rollback remains open. No panel timing or electrical changes.
- c340b44: diagnostic memory accounting now reads meminfo once, preserves
  field order/format and reports unknown for missing MemTotal/Available.
  Exact-output and missing-field fixture added. Recovery 47862041312 passed;
  CI 47862041336 pending at checkpoint.
- pstore feasibility: retained resume is not equivalent to watchdog/cold
  reset retention; SPL contract excludes reset/sizing only on retained path.
  Do not reserve arbitrary RAM or enable ramoops without a checked physical
  carveout, CMA compatibility and actual cold/watchdog reset evidence.

Request full stage 14 qualification after completed 47857253319; CI of the
latest diagnostic change is also part of the full build. No merge to main
or changes to upstream Kaarne. Repeat payload audit on resulting artifact.

Final software checks on c340b44 completed successfully: CI 47862041336
and Recovery 47862041312. Stage 14 full qualification request 47862598464
on 81cf1fa is queued; this does not establish successful ARM/physical
qualification of stage 14 yet.

## Checkpoint 15 — in progress

Stage 14 full firmware 47862598464 failed in Debian rootfs job
146781334742, not in compilation or GTK focus recovery: the new real
xterm fixture could not allocate a PTY (errno 19, get_pty). The build
chroot had private procfs but no mounted devpts instance. Add a test-only
namespace launcher with private devpts, support both ptmx node and symlink,
and retain the actual xterm assertion. Use it for both screen orientations;
no production rootfs mount or package changes. New full build requested.

- Added native CI regression using a minimal chroot and util-linux script
  to allocate a real PTY for legacy node, relative symlink, absolute symlink
  and missing ptmx entry points. Verify proc/devpts mounts disappear after
  each invocation and host D-Bus/runtime paths are not inherited.

- Device controller: isolate atomic_save/desktop_patch scratch variables in
  subshells, skip byte-identical newline-terminated scalar preference writes,
  and keep manual light/LED preference changes during sleep from re-enabling
  the physical outputs. Explicit awake still restores both independently and
  retries on error. Existing settings lock and power-policy helper unchanged;
  test actual controller sleep/preference/restore/dim/undim sequence and inode
  preservation. Host tests pending, no electrical behavior certification.

- Session lifecycle: direct exec for managed DE handoff, preserving the
  existing X11 check and generic marker semantics; no additional resident
  dispatcher or child to relay signals. Manual diagnostic dispatcher kills
  and reaps its own bridge, not the managed bridge. Locale selection uses
  a shell read loop with the same first-assignment and allowlist semantics.
  Functional fixture checks the actual managed PID, DE exit code, and
  synchronous manual teardown. CI pending.

- Rootfs installed package check: remove duplicate verification of
  pb626-runtime and explicitly reject nonzero dpkg/dpkg-query status even
  with empty stdout. Test the exact build helper on missing status,
  verification mismatch/error, dependency query error/unexpected dependency,
  audit text/error, and one verification per package. Temporary helper is
  removed before the rootfs inventory; no runtime dependency changes.

- Installer manifest review: reject ambiguous relative aliases, empty path
  components and traversal, still accept standard sha256sum ./file prefix.
  Hash BUILD-COMMIT/raw/kernel/DTB bytes exactly once when loading them for
  pair validation; keep streaming checks for the large image and other
  files, preserve independent recovery CID/geometry and CRC constraints.
  Add invalid alias and verified-bytes fixtures. No on-device writes.

- On-demand diagnostics: eliminate one awk fork per process by reading
  only to the Pss field; validate amount/unit, skip vanished or malformed
  samples. Focused power report uses one shared scalar emitter and shell
  reads for USB IDs, CPU idle and sleep attributes; preserve generic full
  snapshot handling of multiline files. Existing privacy/format fixtures
  retained and malformed PSS fixtures added. No periodic process added.

- Soak: explicit begin/end/status for each probe, bounded userspace TERM/KILL
  deadlines and video runtime-PM state. Preserve existing sync cadence and
  report limitations for D-state and lost buffered markers. Fixture executes
  one actual sample with failed watchdog/journal probes and verifies continued
  collection, markers, and unchanged sync count. No new daemon.

Checkpoint 15 verification: real PTY allocation and private mount teardown
passed on a950e22 (CI 47868157618, Recovery 47868157925). Full retry
47867907266 on d2f90b8 remains in progress in Debian rootfs; all other
executed jobs passed at this checkpoint. Stage 15 runtime changes are not
included in that build. Controller checks passed on 50b0ea7 (CI 47868433264,
Recovery 47868433325). Managed PID fixture initially wrote a literal dollar
instead of the PID; fixed in 651cc8b. Package fixture initially expected 10
rather than 11 packages; replaced count with exact sequence in 5421a6f.
Combined CI 47869761410 and Recovery 47869761474 passed, including installer
checks. Diagnostics CI 47870065586 and Recovery 47870065472 passed on
3d4eec1. Soak b45d9c4 Recovery 47870771401 passed, CI 47870771298 still
running. Do not infer physical qualification or close broad audit tasks
from these partial improvements.

Soak CI 47870771298 subsequently completed successfully; Recovery
47870771401 was already successful. Full ARM retry remains independent.

## Checkpoint 16

Full retry 47867907266 on d2f90b8 passed all executed jobs, including
Debian rootfs 146800246368 (actual installed ARM keyboard GTK/xterm
fixture, pixmaps shown=497040 hidden=0), Windows installer and Qualification.
Optional compiler/kernel audit matrices were skipped, as configured.
Stage 15 final CI 47871455877 and Recovery 47871456127 passed. Request
full stage 15 qualification and baseline vs d2f90b8 payload audit now.

- Actual baseline vs d2f90b8 payload audit 47877328921: 22878 -> 22863,
  same 15 intentional removals, zero additions or metadata changes,
  43 changed contents, same package names. Emitted inventory verified.
- 6ebf0c5 bounded asynchronous helper allocation to declared byte limit
  plus terminator. Initially the catalog patch lacked trailing unchanged
  context (CI 47877722454 rejected it); d6cb55d restores three exact
  upstream context lines. CI 47878110962 / Recovery 47878110079 passed.
  Boundary tests exercise 512 KiB / 8 MiB, invalid and overflow lengths.
  No changes to job slots or timing; this is a capacity bound, not PSS.
- 0d85700 compares hardlink equivalence classes rather than tar link
  direction. Tests cover chain targets, reversed carrier and unlinking
  equal-content files. Expanded workflow 3486df6 checks actual native,
  Recovery, Windows kit, diagnostics files, verifies their manifests and
  build identities, and compares published artifact names. CI 47878552941
  and Recovery 47878553063 passed; expanded audit 47878535376 passed,
  artifact 16085877379. Inspected actual ZIP comparison: no hardlink
  groups added/removed, all 15 rootfs removals expected. Outer file counts:
  native 20->21 (manifest), recovery 17->17, Windows 85->87 (layout JSON
  and serial-recovery module), diagnostics 5->5. No outer file removed,
  all 12 artifact names identical. SHA256 changes: 14 native, 12 recovery,
  20 Windows, 4 diagnostics. Native config/DTB/module digest/BT0 menu
  unchanged; kernel zImage/raw/recovery images differ. Source pin and
  config script match baseline; old deep PM/SRAM patch series consolidated
  earlier; no assertion of byte equivalence of changed binaries. ACL/xattrs
  not assessed. Repeat on final revision; stage artifacts not all compared
  internally (only names for stages outside the four deliverables).
- efa3a2d: checked ordinary relative inline Markdown paths in 38 tracked
  Markdown files, excluding fenced blocks/external links/anchors. Found
  one missing historical test link; fetched exact file from published
  960b71e and pinned that link. Local 8042c3d not resolvable through API;
  retain historical wording rather than assert a new model result.
- cf070e6: strict scalar read of idle-network and live operstate, reject
  incomplete/multiline/whitespace samples; valid explicit opt-out still
  allows network-connected idle sleep, VBUS and battery gates unchanged.
  Fixture tests malformed samples and explicit opt-out. Recovery passed;
  CI 47879423093 pending at checkpoint.
- Stage 15 full run 47877323492 on 9a3db28: Debian rootfs 146832927804
  passed; Windows installer/Qualification not yet completed at checkpoint.
  No new request until this run concludes.

Stage 15 full run 47877323492 completed successfully, including installed
ARM rootfs 146832927804, Windows installer validation 146841207617,
Qualification 146841615203. Final stage 16 software CI 47879423093
and Recovery 47879422996 passed on cf070e6. Request full stage 16
qualification and expanded baseline vs 9a3db28 audit now; no overlap
with the prior full run. Keep all remaining broad/physical tasks open.

## Stage 17: finite closure of original audit requirements

Return to the original audit rather than indefinite follow-up reviews. Source
review completion is recorded separately from physical behavior and from a
pending full-build gate in CLEANUP-STATUS.md. No hardware defect is closed by
reclassification. In particular, original root-cause tasks remain visible.

- 3862c6a removes recursive SD alias dispatch and redundant discovery; CPU
  governor rollback journal is transient /run state. CI/Recovery 47882183398 /
  47882183368 passed.
- e8fa1a0 validates timed-idle RTC reads, conservative wake attribution and
  failure handling: 11 cases. CI/Recovery 47882846342 / 47882846634 passed.
- 4f6e614 checks installed systemd default/multi-user/sleep/suspend/poweroff/
  reboot targets and rejects cycle-breaking messages even on successful exit.
  CI/Recovery 47883134673 / 47883134772 passed; full rootfs graph test pending.
- 1fefdc9 fuses approximate A2 eligibility into preparation. 1024 differential
  cases compare old and new behavior. Renderer 146854700053, CI 47883628389,
  Recovery 47883628219 passed. No panel timings or waveform changes.
- Full stage 16 ARM run 47880116082 passed on 347b110. Expanded audits
  47880115984 (stage 15) and 47884255591 (stage 16) passed: 15 intentional
  removals, 0 additions/metadata/hardlink changes, 45 changed contents.
- df10a9d source inventory in artifact 16086669845 covers all 313 tracked
  paths. All 24 no-literal-reference paths classified in status register:
  implicit discovery/install, DT variant assembly, or opt-in experiment docs.
  Text references are hints rather than a proof of runtime reachability.
- 931acfc adds direct sleep/settings contention and independent light-level
  checks. CI/Recovery pending at checkpoint.
- Original controller duplication, contact/gesture/report separation,
  renderer source review, startup ownership, installer protocol/structure,
  build configuration and compatible diagnostic collectors have explicit
  software closure criteria and evidence in the register. The remaining
  concrete acceptance gates are listed in section 16 there. Do not change
  timings/parameters or remove fallbacks without physical evidence.

Request full stage 17 qualification on the resulting checkpoint. Preserve main
and pinned upstream unchanged. Final comparison and hardware acceptance remain
open; this is not a release/merge approval.

## Stage 18: boot graph correction, event-driven OSK and job isolation

- Stage 17 CI/Recovery 47885229667/47885229516 passed; full 47885218601
  failed installed Debian rootfs graph on an SSH ordering cycle. Debian's
  vendor socket has explicit Before=sockets.target, which a drop-in cannot
  remove. c4ef6d6 provides a local complete socket unit, preserving the
  port, service activation, normal boot and disable markers, guard and
  shutdown ordering. CI/Recovery 47889972832/47889972856 passed. Full rerun
  47890372262 requested on a0fb499; no claim of completion yet.
- Onboard 1.4.1 AT-SPI tracker/AutoShow were reviewed: deferred focus events,
  current editable object, single-line caret recovery, manual visibility lock.
  7326811/0310473 adopt these principles in existing C code without importing
  Onboard, dependencies, or resident processes. Initial patch application
  failed because of a missing final newline; corrected in 0310473.
  CI 47891025261 and CI/Recovery 47891406034/47891405961 passed, including
  GTK focus/Tab, explicit dismissal and caret, xterm and manual lifetime.
- c1b013f exercises real isolated helper process groups and settings fixtures,
  slot independence, deadlines, cancellation and lifecycle priority. The new
  fixture also runs during full ARM qualification; no hardware is invoked.
- dbe2c20 probes NEdit (Motif) and Dillo (FLTK) in isolated X11/AT-SPI,
  verifies manual toggle and requires automatic show if an editable semantic
  focus is exposed. Missing accessibility is reported, not counted as an
  automatic-show pass. CI 47892263166 pending; Recovery 47892263218 passed.
- Do not enable ramoops speculatively: retained-DRAM resume is not evidence
  of surviving a watchdog/cold reset; a valid carveout and physical retention
  proof remain required. Historical rootfs tar without ACL/xattr flags cannot
  prove historical ACL/xattr equality; final direct-image comparison remains open.

No main/upstream changes. The latest full request does not include later OSK
or job fixture changes; repeat after the active build ends and latest CI passes.

## Stage 19: confirmed boot graph and actual ext4 metadata

- Full retry 47890372262 on a0fb499 passed all executed jobs, including
  Debian rootfs 146879205050 (Installed boot/suspend/shutdown unit graph: OK),
  Installer validation 146890304093 and Qualification 146890755220.
- Actual NEdit and Dillo test 47892263166 passed manual toggle; both report
  AT-SPI=no-application and automatic-visible=0. No arbitrary window-class
  heuristic added. Dillo is optional, not in build-debian-base runtime.
- 98db528 extends audit to a read-only, no journal replay, sparse loop
  mount of actual direct ext4 images; every nonempty xattr, including ACL
  and capability data, is compared by name and SHA256. Audit 47893440297
  passed on baseline vs 347b110: exactly one attributed path in each,
  no xattr differences, same hardlink groups and package names, 15 planned
  tar path removals and 45 content changes. Artifact 16092497388.
- Checked inline fragment references in all 38 Markdown documents. Seven
  explicit qualification IDs exist in both index and historical report;
  corrected stale halo heading link. Updated live SSH and OSK documentation.
- Pstore feasibility source review: RAM range and reusable CMA are known;
  no demonstrated crash-surviving reservation. Retained-resume contract
  does not certify watchdog/cold boot memory. Defer physical retention gate
  without speculative kernel/DT/SPL changes; no panic or reset authorized.
- Request full build containing OSK/jobs changes, separately audit completed
  a0fb499. This does not constitute a release approval.

## Stage 20: inspect the actual a0fb499 audit and direct image

- Downloaded and inspected audit 47894356087, artifact 16094376056.
  Baseline 91e1eb3 vs a0fb499: 22,878 -> 22,862 archive paths, 17 removals,
  1 addition, 1 metadata change and 45 content changes. The extra two
  removals are the old SSH socket drop-in and its directory; the addition
  is the replacement local ssh.socket, and the metadata change is its
  enablement symlink. The 15 prior removals, package names, hardlink
  groups and direct ext4 xattr equality match the previous evidence.
  All outer deliverable paths remain present; new paths are the native
  inventory and Windows layout/serial modules. Artifact names unchanged.
- The source inventory's zero-literal-reference runtime paths have
  implicit consumers: copied rootfs overlays, shell brace/glob expansion,
  DT fragments, KOReader patches, desktop files and icons. Do not remove
  files solely because their basenames have no literal references.
- Prior conventional file metadata, device numbers, hashes and hardlink
  groups came from tar, not the flash filesystem. Reuse the inventory
  parser on a streaming tar of the read-only mounted ext4, including
  canonical hardlink groups, and retain direct-to-direct and
  archive-to-direct diffs alongside xattrs. No new runtime code or
  temporary uncompressed archive. Differences are review evidence,
  not a PASS of behavioral equivalence; no paths excluded.
- Keep the five open items and physical qualification open. Full build
  47894356525 on 2bbac32 was still running when reviewed.

### Stage 20 full-build evidence

- Full ARM build 47894356525 at 2bbac32 concluded success. Debian rootfs
  job 146893487912 reports Installed boot/suspend/shutdown unit graph: OK;
  Installer validation 146899804606 and Qualification 146900184576 passed.
- 650d30f only changes audit tooling, its fixture and documents, not the
  installed firmware. Request expanded comparison of this successful
  2bbac32 delivery against the original baseline. Expanded audit
  47897068008 on a0fb499 was still in progress when reviewed. No new full
  build requested; the exact final revision gate remains open.
