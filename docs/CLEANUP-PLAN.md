# Cleanup and release plan

Historical cleanup: [status](CLEANUP-STATUS.md), [PR #37](https://github.com/BlackF1re/pb626-linux/pull/37).

1. Remove obsolete code, duplicate paths and unnecessary resident work without losing features.
2. Qualify each change in CI and a complete ARM firmware build.
3. Finish UI and resource review; retain hardware experiments until measured.
4. Complete [hardware acceptance](HARDWARE-QUALIFICATION.md), including backup and independent FEL recovery.
5. Review and merge after owner approval.

Pinned baseline: `91e1eb37b2b5f5165c21a5048fe7ed8227ebe884`.
Do not weaken electrical, storage, authentication or recovery contracts for size or speed.

[Detailed stages 1–20, original evidence and decisions](https://github.com/BlackF1re/pb626-linux/blob/0354746775b1511322db9984da16f86ea6bd4473/docs/CLEANUP-PLAN.md).
