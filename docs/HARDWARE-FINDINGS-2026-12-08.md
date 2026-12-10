# Hardware qualification follow-up — 2026-12-08

Historical report for the December 8–9 test cycle; branch names, run states and pending actions below are recorded as they were at that time. For subsequent acceptance, use [qualification history](PB626_QUALIFICATION_HISTORY.md) and [DVFS](DVFS.md).

Tested image: `78ff18949f9bf7ecbb66ce04feaf6ce5dc773f3b`, build 48017084817. These are observations from the operator, not new hardware qualification results. Baseline comparison A02 was explicitly excluded. Next untouched planned test: B09.

## Findings and changes

| ID | Observation / requirement | Branch response | Status |
|---|---|---|---|
| B18-01 (P0) | Home must escape an ordinary full-screen app when Home/Apps/Recent assignments are absent. | 9d0a1a0: consider the foreground application as well as EWMH fullscreen; keep existing lock guard. | RETEST; root cause not proven |
| B01-01 | Home on a later desktop page must return to page one. | 9d0a1a0: first-page action. | RETEST |
| B07-01 | Status hold should fire at threshold, not release; no extra tap. | 9d0a1a0: hold deadline and release consumption. | RETEST |
| B07-02 | Status hold should open status-bar settings directly. | 9d0a1a0: targeted navigation. | RETEST |
| B08-01 | Settings order: status, navigation, app tabs. | 9d0a1a0: reordered. | RETEST |
| B08-02 | Equal visual panel seams. | 9d0a1a0: consistent navigation seam thickness/color. | RETEST |
| B08-03 | Shutter must span the full length of its status bar, not merely be attached to part of it. Top/bottom: full-width horizontal; left/right: full-height narrow vertical, mirrored, except corners owned by perpendicular docks. | 9d0a1a0: geometry, vertical tiles, span assertions. | RETEST |
| B04-01 | Integrated square clear button in all shell search fields and searchable dropdowns. | 9d0a1a0: shared search field, clear targets and handlers. | RETEST |
| B20-01 | Wrong-PIN message temporarily replaces prompt. | 9d0a1a0: use existing retry interval. | RETEST |
| B20-02 | Lock strings and date use system locale. | 9d0a1a0: use configured locale. | RETEST |
| B06-01 | Central Recovery and reset section; separate non-destructive resets with confirmation. | dc90aa4: six existing reset actions centralized. | RETEST |
| B03-01 | Font size must change row metrics and pagination. | dc90aa4: adaptive root settings and provider lists; other form widgets not fully converted. | PARTIAL / RETEST |
| B13-01 | Monochrome local terminal apps, including directly launched htop. | f883cf4, b3c73ec: local graphical shell TERM, NO_COLOR, bashrc and build checks; SSH/serial unchanged. Hardcoded color escapes not universally prevented. | RETEST |
| B02-01 | Four-angle Display instruction does not match actual two-mode rotation. | 265c64e: checklist now tests portrait/landscape via shutter. | DOC updated; B02 RETEST |
| B02-02 | Switching frontlight should not redraw unchanged brightness controls. | ce9f465: stable brightness visual state, tile damage when unchanged, preserve larger damage. | RETEST |
| C04-01 | USB ACM login gets cursor-position responses (e.g. ESC [ 1 ; 1 R); first login fails, second works. | No auth/getty change without identifying sending process and terminal client. Capture startup exchange in both directions; check a second terminal client and reconnect. | OPEN |
| SEC-01 | Cooldown, max PIN attempts, text password and optional hint. | Deferred by operator; no security-policy changes. | DEFERRED |

## Actual operator results — update 2026-12-08

### Test environment and evidence

- PC: Windows 11; PowerShell 5.1.
- PocketBook: candidate already installed; access to on-device terminal.
- Backup: operator reports a complete, verified backup.
- Baseline comparison: deliberately not performed (A02 excluded by instruction).
- Package validation: `PB626.ps1 -Action Validate` completed successfully. The console verified package build/commit `78ff18949f9bf7ecbb66ce04feaf6ce5dc773f3b`, 86 files, DTB profiles `ncm` and `rndis`, standard profile, raw kernel 6,376,960 bytes, 282 mapped rootfs chunks, and bootloader SHA256 `b0f25dfb398c426bfa9569ac9979f91b0228623a60c345edbfb8940f84e1ad4c`.
- Important: these results describe the installed candidate `78ff...`, **not** the firmware rebuilt with the cleanup-branch fixes below. No patched candidate has yet been installed or hardware-regression-tested.

### Completed operator stages

| Stage | Status | Confirmed checks / detail | Outstanding note |
|---|---|---|---|
| A01 | PASS | Windows package Validate succeeded as above. | — |
| A02 | EXCLUDED | Baseline comparison intentionally skipped. | Do not infer baseline performance deltas. |
| A05 | PASS (operator statement) | Full verified backup available. | Preserve private backup/CID data. |
| A06 | ALREADY INSTALLED | Candidate is installed before this session. | No reflash was performed as part of these tests. |
| B01 | PASS | Center/four corners; Left/Right/Home/Menu; short Power; touch and physical keys after rotation; no false/double events. | Home action on desktop should jump to page 1 when currently on a later page (fix committed; retest on patched build). |
| B02 | PARTIAL / RETEST | Quick-settings rotation between supported portrait and landscape modes works. Four separate angle controls are not required. | The earlier per-orientation checks for image, menus, edge buttons, scrolling, OSK, docks and residual bands were not confirmed. Test those in both supported modes on patched image. |
| B03 | PASS (quick visual sweep) | Three themes; portrait/landscape; minimum/maximum font. No immediate visual defect observed. | Font scaling should adapt row widths/metrics and list pagination, not only glyph size; code change partial, retest. |
| B04 | PASS | English/Russian keyboard search; empty result for nonexistent query; result navigation; back retains context; parameter search; clear query. | Add an integrated square clear-X affordance to all relevant search fields/searchable dropdowns; code change committed, retest. |
| B05 | PASS | Exit without Apply retains old value; Revert; Apply; persistence after reopening and reboot; original value restored. | — |
| B06 | PARTIAL | Reset cancellation leaves settings unchanged; Appearance reset works; user data preserved. | Navigation, Statusbar, Tabs, Quick settings, Desktop reset scopes; unaffected sections; shortcuts/folders preservation were not verified. Proposed central “Recovery and reset” menu; code change committed, retest. |
| B07 | PASS with UX defects recorded | Hide/restore statusbar and nav bar in both orders; disable nav buttons leaving one; hold visible panel opens settings; restore initial configuration. | Hold action fired on release instead of hold threshold and opened generic settings, not Statusbar settings. Both fixes committed; retest. |
| B08 | PASS | Status/nav panels at all four edges; same-edge placement; no overlap; app-tab switching and focus restoration; minimum panel size; rotation geometry; original configuration restored. | Additional requested layout refinement: settings order status → navigation → app tabs; thinner separator between nav and tabs; side statusbar opens a full-height, narrow, attached shutter. Code committed; retest exact geometry. |
| B13 | PASS (functional) | Mousepad/LXTerminal text input; taps outside field; focus changes; app switching; app menu open/close; 90° rotation; manual OSK close. | htop rendered colour; monochrome policy committed for local graphical terminals, including shell defaults. Retest htop and other terminal apps; remote SSH/serial intentionally unaffected. |
| B18 part 1 | PASS | Short/long/double gesture ×5; no unintended short event for hold/double; persistence through reboot; restore original assignments. | — |
| B18 part 2 | NOT CONFIRMED (original fallback case) | Full-screen app; Home/Applications/Recent mappings removed. Home did not return because the Home action was disabled/unassigned in that configuration. | Later explicit Home assignment + touch-toggle test demonstrates the B19 rescue workflow, not automatic fallback with all mappings absent. B18 remains open pending retest. |
| B19 | PASS | Physical-button recovery: touch was toggled off; Home action returned to desktop; touch was re-enabled with its assigned toggle. | This confirms the rescue path; it does not close B18's no-mapping fallback case. |
| B20 | PASS | Lock opens; wrong PIN rejected; OSK works; Home/Menu/gestures/touch toggle cannot bypass; correct PIN unlocks; image/focus/input restored; lock persists over sleep/wake. | Localize prompt/date; temporarily show “Incorrect code” in prompt location; code committed, retest. Deferred future policy: cooldown, max attempts then password, optional hint; password text string and PIN disabled under that policy. No policy change made now. |

### Additional observations retained

1. USB serial first login displayed cursor-position response bytes at the login prompt (for example `^[[1;1R` and repeated `^[[24;80R`), followed by `Login incorrect`; a subsequent root login succeeded. Terminal access works, but the origin of these CPR/DSR responses is not yet isolated. Do not alter getty/authentication blindly; investigate terminal-side query/response handling and compare another client.
2. Frontlight slider and +/- controls visually repainted when only the brightness state was toggled; intended unchanged controls should remain stable. Partial-damage fix committed; hardware retest pending.
3. Reset actions should be grouped under a dedicated “Recovery and reset” settings destination. Branch change exists; not yet tested on device.
4. The side shutter requirement is **full length of the statusbar**, not a short popup merely docked to its edge.

### Branch fix / CI state (source validation only)

Fixes are present in `feature/repository-cleanup` / PR #37 and await hardware regression on a newly built image. CI and Recovery tests completed successfully for:
- `9d0a1a0`: CI run 48062531708; Recovery 48062531750.
- `dc90aa4`: CI 48063076349; Recovery 48063076305.
- `265c64e`: CI 48063606720; Recovery 48063606732.
- `ce9f465`: CI 48063818562; Recovery 48063818570.
- `8f3ea5f`: CI 48064028407; Recovery 48064028396.

Passing CI/Recovery is not proof of hardware behavior. The original candidate's run and source-branch CI results must not be conflated.

### Next sequence

1. Build/package the current cleanup branch; identify exact artifact/run and validate it on Windows before installation.
2. Install only after confirming backup and recovery prerequisites; record the new flashed image hash/commit.
3. Hardware regression first: B18/B19 fallback, B07 hold/direct settings, B08 dock/shutter geometry, B13 monochrome terminals, B20 locale/retry display, B02 orientation rendering, B03 adaptive scaling, B04 clear-X, B06 reset scope, B02 frontlight partial redraw.
4. Then continue the next untouched planned case B09.
5. Investigate the USB ttyGS0 CPR/DSR login noise separately. Keep A02 excluded unless explicitly reinstated.

Do not count any cleanup-branch fix as hardware PASS until the corresponding check is repeated on the exact newly flashed image.


## Full firmware build request — 2026-12-08

- Triggered the repository's dedicated full pipeline via `.github/firmware-build-request` (push event, not the lightweight PR CI).
- Workflow run: [48066753016](https://github.com/BlackF1re/pb626-linux/actions/runs/48066753016).
- Immutable build source SHA: `b7ac394a187fbc06916e0f0ea5e7887e567d7056` (cleanup branch at request time; includes fixes through `2cc49d7` plus the build-request marker).
- Pipeline: `.github/workflows/request-firmware.yml` → reusable `.github/workflows/megi-fel.yml`; includes kernel, Debian base/native, diagnostics, bootloader, recovery, FEL host, Windows host and installer kit, and qualification gate.
- Experimental kernel-size/compiler audit explicitly disabled.
- Latest observed status: **in progress**. Completed successfully so far: Debian base integrity (cache hit), PowerShell 5.1, FEL host tools, BT0 hook. Still running at last poll: kernel toolchain/build, diagnostics, Windows host tools, shared DDX, recovery tests, scripts/host tests, and E Ink renderer. Optional compiler-audit matrix skipped as requested.
- No final installer/full-build report artifact available yet. Do not treat this as build success or hardware qualification until the workflow's final gate completes.


### Full build progress snapshot — run 48066753016

Source SHA is pinned at `b7ac394a187fbc06916e0f0ea5e7887e567d7056`; later branch update `5198750` changes only this progress document. At last poll the full run remained `in_progress`.

Completed successfully and uploaded: kernel stage, Debian base stage (integrity/cache check), bootloader stage, RAM recovery, diagnostics, eMMC tools, FEL host tools, Windows host tools, SPL emulation report, PowerShell 5.1, Recovery tests, shared DDX, E Ink renderer, BT0 hook, and Windows host-tool validation. The kernel was validated from its cache; the stage is stamped for this run. Experimental audit matrices are skipped intentionally.

Still active at last poll: the CI Scripts/host-tests step and Debian rootfs job (installing build tools after downloading/verifying the base). Debian native firmware, Windows installer-kit assembly/check, and final qualification gate have not yet completed. No final `pb626-full-build-report` or `pb626-windows-installer` artifact yet; do not declare overall success until those and the gate finish.


### Full build progress — latest snapshot

- Workflow run `48066753016` is still **in progress** (source SHA `b7ac394a187fbc06916e0f0ea5e7887e567d7056`).
- Completed successfully: kernel stage; Debian base stage; diagnostics; Windows host tools; PowerShell 5.1; shared DDX; FEL host tools; recovery package/tests; scripts/host tests; E Ink renderer; BT0 hook; RAM recovery; SPL/bootloader; Cortex-A8 model/emulation. Artifacts currently include `pb626-spl-emulation-report`, `pb626-debian-recovery`, `pb626-emmc-tools`, `pb626-debian-base-stage`, `pb626-diagnostics`, `pb626-fel-host-tools`, `pb626-kernel-stage`, `pb626-bootloader-stage`, `pb626-windows-host-tools`.
- Remaining active stage: `Build Debian firmware` in Debian rootfs job. Debian-native artifact, Windows installer kit and final qualification/report gate are not yet available.


## Full build failure diagnosis and rebuild — 2026-12-08

- Failed run: [48066753016](https://github.com/BlackF1re/pb626-linux/actions/runs/48066753016), rootfs X11 audit aborted in `audit_wifi_modals` at `assert(search==1&&matches==1)`.
- Diagnosis: the implementation now intentionally creates two distinct `EXT_FILTER` hit targets for the inline search widget (entry target `arg=0`, clear-square target `arg=-1`). The regression audit still counted all `EXT_FILTER` targets as one, so the test's expectation was stale; the option filter itself had one matching Home/MAC option. This was a test assertion mismatch, not a compiler or package build error.
- Fix in `patches/kaarne-pb626.patch`: audit now separately asserts one search entry, one clear target, one matching option; invokes clear target and verifies the filter empties. Corrected unified-diff hunk count; all patch hunk counts validate.
- Patch commit: `4d0745a18c7d0fd27cc969da62c58f5a1d186688`; hunk header correction: `57031fa70841e5836273976691db3537232672aa`.
- PR CI run [48068619623](https://github.com/BlackF1re/pb626-linux/actions/runs/48068619623) passed.
- Full rebuild requested with experimental audit disabled: [48068685905](https://github.com/BlackF1re/pb626-linux/actions/runs/48068685905), immutable source SHA `0adea6f4af2d588276234d1fcee626822d293bf6`. At this snapshot all CI, kernel, base, Windows host, FEL, recovery, SPL and emulator jobs have passed; Debian firmware/rootfs build is still running. No final qualification or installer artifact yet.


### Second rebuild finding and current attempt

- Rebuild [48068685905](https://github.com/BlackF1re/pb626-linux/actions/runs/48068685905) passed the compiled Wi-Fi modal audit in both portrait and landscape; it then failed in the pinned upstream `tests/docks.py` fixture at `Status off persisted`.
- Cause: the downstream patch intentionally reordered the Panels category list to Status bar / Navigation panel / Application tabs, but the test fixture still clicked the second row, thereby opening Navigation settings and toggling the navigation panel instead of status visibility.
- Corrected the fixture click to the first row (Status bar) in `patches/kaarne-pb626.patch`; product behavior was not changed. Patch hunk counts remain consistent.
- Third full pipeline [48070793867](https://github.com/BlackF1re/pb626-linux/actions/runs/48070793867), source SHA `b1e1cc1dda3f6b8d32682c98b9c52aad2c83c1fc`, is running. All completed jobs so far pass; Debian rootfs stage has started. Await final native/X11 audits and installer/qualification gate.


### Third rebuild — rootfs gate passed

- Full run [48070793867](https://github.com/BlackF1re/pb626-linux/actions/runs/48070793867), source SHA `b1e1cc1dda3f6b8d32682c98b9c52aad2c83c1fc`.
- **Debian rootfs/firmware job: PASS.** The `Build Debian firmware` step and `Verify and stamp firmware` completed successfully after the prior Wi-Fi audit and dock fixture corrections. The compiled X11 suite, snapshots, dock integration, installed keyboard settings and app-OSK tests are within that step; its success means the complete sequence passed.
- Produced `pb626-native-debian13-armhf` (831,970,415 bytes) and `pb626-ui-package-review` (6,330,680 bytes), plus all prerequisite stage artifacts.
- Current remaining workflow: Windows installer assembly/validation and final Qualification report. Do not yet label the full workflow green.


## Full production build — final result (2026-12-08)

- [Workflow run 48070793867](https://github.com/BlackF1re/pb626-linux/actions/runs/48070793867): **SUCCESS**; qualification artifact says `PASS`.
- Built source SHA: `b1e1cc1dda3f6b8d32682c98b9c52aad2c83c1fc` (patch with both audit-fixture corrections).
- All 13 required qualification dependencies reported `success`: host-checks, restore-checks, PowerShell 5.1, kernel, Debian base, bootloader, FEL host, diagnostics, Debian native, recovery, Windows host, Windows kit assembly, Windows kit validation.
- Artifacts: `pb626-native-debian13-armhf` (831,970,415 bytes), `pb626-windows-installer` (486,992,635 bytes), `pb626-ui-package-review` (6,330,680 bytes), `pb626-full-build-report` (440 bytes), plus recovery, FEL, bootloader, SPL and host tools.
- The qualification JSON explicitly limits scope to **compilation, packaging and host/model tests; no hardware qualification**. Experimental compiler/kernel audit matrices were intentionally skipped per request.
- The two iterations were stale assertions in the downstream test fixture, not changes to the runtime behavior: the Wi-Fi audit had to count the inline clear target separately; the docks fixture had to select row 1 after the panel menu was reordered.


## Patched candidate installed — next hardware audit

- Operator reports that the successful rebuilt image was flashed and the book rebooted. Expected build source: `b1e1cc1dda3f6b8d32682c98b9c52aad2c83c1fc`, run [48070793867](https://github.com/BlackF1re/pb626-linux/actions/runs/48070793867). Exact installed-image identity, new kit Validate and installation/readback log have not been independently supplied; record them under A01/A06. This is an operator installation report, not a new functional PASS.
- Practical checklist: [HARDWARE-CHECKLIST-RU.md](HARDWARE-CHECKLIST-RU.md), 60 ordinary scenarios and 8 separately authorized LAB scenarios, not the entire 696-criterion historical registry.
- A02 remains excluded. A03/A04/A07/A08 lack complete evidence in the previous audit; A05 backup was reported verified. Do not reflash just to repeat A06.
- Safety first: verify independent recovery and ordinary boot (A03/A04/A07/A08) and console access (C04), then B18/B19/B07/B20. B19's prior PASS covers the explicit touch-toggle rescue only: the no-assignment automatic touch restoration remains unverified.
- Regression and completion: B01/B02/B03/B04/B06/B07/B08/B13/B18/B19/B20. B03 previous quick visual sweep is not proof of every settings-page/theme/orientation combination. Check frontlight partial damage under B11/D01. B05 historical PASS retained as evidence, not automatically a new-image PASS.
- Untouched interface scenarios: B09–B12, B14–B17.
- Network and USB: C01–C13; USB serial was used previously but C04 policy/reconnect/CPR issue is not closed.
- Power, RTC, storage: D01–D11. E Ink, resource use, stability: E01–E08; E07 soak follows other ordinary checks, E08 is evidence collection on naturally occurring failure.
- F01–F08 remain separate LAB scope, requiring their documented prerequisites and explicit approval; no intentional hardware faults or destructive restore are part of ordinary acceptance.
- No functional outcome for the patched image is marked PASS yet. Record each subsequent operator result with its exact scope and update this journal.


## Patched-image operator findings — 2026-12-09

New observations after flashing the rebuilt candidate (expected b1e1cc1, run 48070793867). No PASS inferred.

| ID | Observation / requested behavior | Status |
|---|---|---|
| R01 | Lock enabled: sleep pictogram is drawn before lock even on cold boot; show only lock screen in that transition. | OPEN |
| R02 | Perpendicular docks steal corners from side statusbar; statusbar must occupy entire edge, with other docks yielding. | OPEN |
| R03 | Statusbar foreground black even in normal theme; unfilled gauge bars remain slightly gray. | OPEN |
| R04 | Match collapsed statusbar border to shutter perimeter thickness/color; open shared seam should be subtle, with shutter side borders flush to statusbar. | OPEN |
| R05 | Increase shutter depth/width as appropriate to reduce truncation of Russian labels. | OPEN |
| R06 | Icons visibly appear later than other UI elements; investigate loading/render path. | OPEN |
| R07 | Intermittent desktop tap selects app with outline but does not launch it. | OPEN |
| R08 | HID touchpad closes immediately after opening. | OPEN |

Operator continues testing; do not infer cause or hardware fix without evidence.


### Branch response to R01–R08

Implementation commits: `462bf0c` (lock saver, dock geometry, shutter, status palette, tap/icon handling and test fixtures), `d175234` (HID focus handling and diagnostics), `ee37e96` (common icon preloading, stale focus handling, final shutter width).

| ID | Implementation | Status |
|---|---|---|
| R01 | XSecureLock saver draws the sleep glyph only with the actual sleeping marker; cold startup and auth handoff do not draw it. Authentication/grabs retained. | RETEST |
| R02 | Place status dock first, then horizontal/vertical navigation and tabs; full edge including corners; vertical shutter uses full height. Added two real-WM side-status geometry scenarios and updated export geometry assertion. | RETEST |
| R03 | Status rendering uses theme foreground (black in normal theme) rather than softer action/muted colors, retaining unfilled Wi-Fi gauge shade and battery edge shading. | RETEST |
| R04 | Collapsed status seam uses the shutter border color and two-pixel thickness; open joint retains one-pixel quiet seam; attached side borders reach the joint. | RETEST |
| R05 | Side shutter maximum width 384 px instead of 272; horizontal layout capped at four columns instead of five, with more caption width. Arbitrarily long network names or maximum font may still need truncation. | RETEST |
| R06 | Named icons previously loaded asynchronously through a shared helper, with blank pending controls. Prequeue 24 common icons, prioritize requested icon batches over routine probes and provide native fallback while loading. Cache remains bounded; assess optical replacement/redraw and actual timing on device. | RETEST; no timing claim |
| R07 | Defer catalog replacement during pointer capture and ignore stale/transient FocusOut that formerly canceled input. These are concrete cancellation paths, not a proven reproduction of the intermittent defect. | RETEST / root cause unconfirmed |
| R08 | Ignore stale/transient HID FocusOut; genuine focus loss still exits, with USB lease cleanup/neutral reports retained. Added diagnostic messages for X setup, USB lease, enumeration, disconnect and focus failures. Actual exit cause unknown until hardware retest/log. | RETEST / root cause unconfirmed |

Static checks: regenerated changed unified-diff sections against the pinned upstream source and validated old-side line matching; final patch has 273 hunks, count errors 0. No full firmware rebuild or on-device result yet. Latest CI/Recovery workflow snapshot: Recovery tests 48134767611 (ee37e96): in_progress; CI 48134767501 (ee37e96): in_progress; Recovery tests 48134189971 (d175234): success; CI 48134190972 (d175234): in_progress; Recovery tests 48134068671 (462bf0c): success; CI 48134068667 (462bf0c): success. Continue tests on the currently installed b1e1cc1 candidate; later changes require a new build and flash for hardware verification.


### R05/R06 follow-up — 2026-12-09

- `6199d49`: restore up to five columns on a horizontal shutter, retaining two columns on a side shutter. Standard controls remain 80 px; use additional row height and pagination rather than reducing their diameter. Captions use the configured metadata font, measured UTF-8 wrapping and up to two lines; arbitrary long SSIDs or fonts may still require ellipsis. Added compiled geometry/caption assertions, including a Russian two-word label. Verify five columns, Russian labels, touch hit areas, brightness and paging on both orientations and font extremes.
- R06: the early UI-icon dispatcher now respects the existing visibility/modal conditions, and the late dispatcher also respects the suspend transition. No claim of measured device speed or optical improvement.
- All 273 patch hunk counts checked; old-side source matched pinned Kaarne for all 118 shell and seven export-test hunks. CI and Recovery for c9d27f1 passed; new commit runs 48139343675 and 48139341686 were in progress at first poll. No new full build or hardware PASS. R01–R08 remain RETEST; R07/R08 root causes remain unconfirmed.


### Runtime efficiency follow-up — 2026-12-09

- `70af5eb`, `029da52`: bounded Xft scale cache, including primary and fallback font invalidation; visible resource/USB refresh deadlines and removal of duplicate minute-boundary full system sampling. Retain independent battery protection and hardware fallback. Test scale switching and font reload.
- `8977f5c`, `6e05391`: GLib/X11 HID keyboard wait integration and live timer fixture. Keep 250 ms USB/focus/lease check and all gesture/exit deadlines; no 20 ms keyboard wakeup when GLib has no due work.
- `c9d111c`, `279d05e`, `e336338`: explicit icon pack precedence, exact packed 48×48 raster cache with bounded records/source reads, source and Debian decoder upgrade invalidation, and local same-extent tab repaint. No embedded icons or new resident daemon. `382751b`, `69ab9e6`, `c60b4db`: host icon-cache test and explicit SVG loader dependency. `942963a`: adjacent-cell X11 pixel preservation test.
- CI on 029da52, 8977f5c, c9d111c and 382751b passed before adding the new dedicated icon regression to CI. The first dedicated SVG test failed at icon loading, not at byte equality; the new run with explicit SVG loader and diagnostics needs verification. Do not interpret earlier CI as covering the new icon test. No firmware build or device measurement yet.
- Device retest: cold/warm icon latency, actual selected pack/fallback, RAM/PSS including Xft glyphs, CPU idle wakeups, clock and battery freshness, visible widgets, same-extent/changed-extent tab titles, HID keyboard timers, disconnect/focus and all R01–R08. Retain existing electrical, storage, authentication and recovery defaults. Measure hardware experiments separately.


## Second hardware pass — 2026-12-09 (firmware requested by 53f687b)

User observations R09–R20. All require hardware retest; new source changes are not in the installed image. No additional full firmware request.

| ID | Observation / acceptance criterion | Source status |
| --- | --- | --- |
| R09 | Desktop editor: widgets must move like applications. | 872e73a, 91ceaf7: saved 2×1 grid anchors, select then tap destination, swap widgets and preserve unaffected app cells on all pages of the existing shared widget layout. Cancel restores snapshot. Need persistence/rotation/geometry tests. |
| R10 | Highlight only the currently selected movable element, not transient cell focus. | 872e73a: suppress generic focus outline for edit cells, explicit widget selection. RETEST. |
| R11 | USB: single radio list, mode-specific content inline immediately after selected row, no alternate generic layout; HID profile actions/settings; ACM terminal parameters; MTP actual exported directories. | ae7b599: specialized paginated list, console parameters and MTP config snapshot, HID actions. Need both orientations and mode transitions. |
| R12 | Searchable default USB mode selector at bottom of USB screen. Initial default ACM. | OPEN: separate persistent boot policy, not current active mode. Preserve recovery and ACM fallback when selected mode cannot start; validate through authorized controller. |
| R13 | Shutter bypass toggle must not repaint unrelated tiles. | 872e73a: separate bypass job kind prevents Wi-Fi/rotation tiles changing availability solely due to bypass. Confirm actual damage on hardware, including async icon load. |
| R14 | Storage: internal first, removable if present with mount/unmount icon, automount switch below. | ae7b599: read-only internal root filesystem free/total, icon mount control. OPEN: automount policy and switch; must preserve removable-only authorization, avoid automount/unmount conflict with active MTP, no root filesystem unmount. |
| R15 | Swipe past last/first page goes back like top-left button. Intermediate size for Back/Next/Search. | 162800a, d9841cf, d29bef8: actual enabled Back action at boundary (not Home/editor/shutter), 80 px controls, X11 gesture fixture. |
| R16 | Close recent-apps view when last application closes. | 872e73a: react to client-list transition from nonempty to empty, return Home. |
| R17 | No paging controls for a single page. | 872e73a, d9841cf: shell and shared paginator skip one-page drawing. |
| R18 | Rotation error with bottom nav, top app tabs, right status bar. | a62dda2: diagnostic failure stage and rollback result; root cause OPEN pending device evidence. Do not relax RandR/input atomic rollback. |
| R19 | Reboot should show same final white or configured shutdown image as poweroff. | 9297120: existing final-frame systemd service also enabled at reboot. WHITE-frame path only; verify configured-image path/ordering separately. |
| R20 | Separate inactivity policy on PIN/pattern lock after wake/boot; timeout/brightness and subsequent sleep configurable in lock settings. | OPEN: separate lock-owned inactivity clock, dim/restore and sleep policy, no password/grab bypass, no reuse of unlocked shell idle timer without checking lock lifecycle. |

First CI caught misleading switch indentation and missing view/action enums in touch-gesture test harness; addressed in 91ceaf7 and d29bef8. Latest aggregate CI not yet established. Preserve the previously installed firmware for continued observation; do not trigger a new expensive build until requested.


### R09–R23 implementation and requested production rebuild

Source before build request: `c3b813178fe1369668a92fe1a4bcd60743d31e9e`. Recovery tests 48167996700: success; CI 48167996704: in_progress. Earlier complete CI 48167668931 and Recovery 48167669037 passed on 84ba631; the later translation and VBUS error-reporting change is included in the new qualification run.

- R09–R10: movable 2×1 widget anchors, app displacement preserving other cells, edit snapshot/cancel and explicit selection highlight. Existing shared grid applies to all home pages. R11: USB radio layout with mode-dependent details; R12: independent persistent default mode, searchable dropdown, initial ACM. R13: independent bypass job. R14: built-in filesystem read-only overview, removable mount controls and persistent automount policy for subsequent insertion. R15–R17: boundary Back gesture, intermediate navigation controls, recent-app empty transition and single-page paginator.
- R18: instrument rotation failure stage and rollback result. No reproduced device failure; remains OPEN pending a log and actual dock-layout retest.
- R19: final-frame service also runs at reboot; user image decoded as reader into a bounded PGM, white fallback on failure. R20: separate lock inactivity settings; initial dim after 30 s, brightness 0%, sleep 120 s after dim, zero disables individual timers. Restore preferred brightness on activity/unlock. Lock sleep uses s2idle.
- R21: reapply USB wake policy before suspend and fail visibly when VBUS wake IRQ arming fails. Existing A13 ENMI wake support retained; duplicate patch removed after CI detected conflict. Physical wake (especially deep suspend) not established. Verify both sleep modes and inspect kernel wake logs.
- R22: charge-only while enabled graphical lock is active, including early boot, actual gadget detach, guard on data mode/legacy/HID activation and resume bind, restore configured mode only after normal locker success or unlocked startup. On unavailable default, stay charge-only. This is a device/session policy, not a security boundary against code already running with reader/root privileges. Independent recovery unchanged.
- R23: existing startup waits for secure input grab, not correct PIN; autostart/shell continue behind lock. Expanded real X11 lifecycle fixture to assert concurrent startup, dim, wrong code and USB restoration order with mocked board adapter. Full-image and hardware results pending.
- All source-level changes require on-device acceptance. No new hardware PASS. In particular R18 and R21 cannot be closed solely by building a firmware. 


## Follow-up source audit and implementation — 2026-12-09

Operator reports the previously self-closing opened HID device now stays open. R08: operator-confirmed improvement on the tested image; preserve existing HID focus handling, separately verify explicit exit, unplug and lock transitions on the new candidate.

- c1258ba: serialize default USB restoration, verified charge fallback, volatile authenticated-session marker and failure-injection tests. CI [48256093133](https://github.com/BlackF1re/pb626-linux/actions/runs/48256093133) and Recovery [48256093027](https://github.com/BlackF1re/pb626-linux/actions/runs/48256093027) passed.
- 37c0f45: lock idle retries, first-use live frontlight preference, MTP snapshot under SD lease, explicit MTP reconnect notice after hotplug, modem parameters and scale-aware USB rows. Full lock lifecycle fixture now simulates first suspend request failure. CI detected the old fixed USB page field count; Recovery passed.
- b7dbc00: page-specific widget anchors with legacy defaults, local app exchange, page swap/removal, cancel and save-failure handling, persistence regression fixture. CI detected missing modem status in old USB fixture, corrected in subsequent test update. Widget visibility remains shared, not unique per page; no new cross-page relocation semantics.
- 3d9598b: verify UDC detach readback; guarded detached state permits screen lock even if service cleanup or HID lease is delayed; do not claim protection if UDC detachment itself fails. Test SD automount and pending/completed bypass repaint using adjacent-cell sentinel. All changes need current CI and full ARM build.
- MTP intentionally does not force reconnection during file transfer; switch Charge → MTP after finishing transfers when a newly mounted card must be exposed. R18 rotation failure, R21 VBUS wake, R07 intermittent launch, B18 rescue, C04 serial CPR and full font/optical/performance measurements require actual device evidence. Polling changes to the secure auth window are deferred until input latency can be checked; no speculative kernel/electrical changes.
- Deferred feature list (HID tablet, expanded credential policy, RTC and optional hardware experiments) remains outside pre-merge scope per owner. No main merge, no new qualification marker, no hardware PASS inferred from CI.


## Hardware follow-up — 2026-12-09, second report

Owner confirms the previous successful image still exhibits R07 (intermittent home app launch) and R18 (rotation with right status bar, bottom navigation and top app tabs). R13: other shutter buttons no longer repaint on a tap on the tested image. This is positive hardware evidence for the tested configuration, not blanket qualification of later changes.

Production candidate ede27a7: [firmware](https://github.com/BlackF1re/pb626-linux/actions/runs/48259123873), [CI](https://github.com/BlackF1re/pb626-linux/actions/runs/48259131943), [Recovery](https://github.com/BlackF1re/pb626-linux/actions/runs/48259131900) all passed, including rootfs, Windows installer and automated qualification. No intervening targeted R07/R18 fix; retain both as OPEN and collect journal and RandR/input/geometry evidence. New shutter features are separate from this qualified build.

### New shutter/widget candidate — separate from the verified ede27a7 image

- 444de5c: opt-in shutter auto-hide, shared 80 px frontlight control; CI 48264551045 and Recovery 48264550824 PASS.
- 0a5c06c: separate top/bottom and left/right draft layout, dimensions, order, enable mask and save/cancel; CI 48265159736 and Recovery 48265159717 PASS.
- be08910: shared ten-source widget catalog, four native configurable instances, desktop/shutter integration; CI 48266108237 and Recovery 48266108222 PASS.
- 646035c: active layout versus catalog, preview and compact-editor pages; current CI and full firmware build pending. Verify selection, swapping across pages, enable/disable, save/cancel, migration, portrait/landscape, both shutter placements, auto-hide on/off, slider drag, local repaint, widget values and resource use. No arbitrary code execution; the first widget implementation has four instances/two fields, not an unlimited widget editor. R07/R18 remain open and must be tested independently on ede27a7 and the next candidate; R08 and R13 confirmed on the previously tested image only.
