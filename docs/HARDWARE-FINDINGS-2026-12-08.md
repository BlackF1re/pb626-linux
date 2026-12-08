# Hardware qualification follow-up — 2026-12-08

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

## Historical run status

A01 PASS; A02 excluded; A03–A08 TODO. B01 PASS, B02 RETEST, B03 preliminary PASS only, B04 PASS, B05 PASS, B06 RETEST, B07 PASS, B08 PASS, B13 PASS, B18 FAIL, B19 PASS, B20 PASS. C04 RETEST (ACM works, SSH not tested). Other scenarios TODO.

Total 68: 9 confirmed PASS, 1 preliminary PASS, 1 FAIL, 3 RETEST, 1 excluded, 53 TODO. The old PASS/FAIL results belong exclusively to the tested image and must not be promoted to the new image. After installing a validated new image, rerun affected scenarios, with B18 first and independent USB console ready. Verify lock/unlock after the locale and prompt changes. Continue B09 only on a clearly identified image.

CI and Recovery tests passed for 9d0a1a0 and dc90aa4 at the time of writing; final follow-up code and build still require verification. No main-branch merge or release is implied.
