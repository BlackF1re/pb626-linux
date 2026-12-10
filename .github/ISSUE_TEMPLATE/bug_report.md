---
name: Bug report
about: Report a reproducible PB626 Linux problem
title: ''
labels: ''
assignees: ''
---

## Hardware and build
- Model / hardware variant (touch controller, eMMC model, panel):
- Stock firmware version:
- Build commit / Actions run and kernel release:
- Boot mode: native eMMC / FEL desktop / FEL recovery
- Host OS, WSL distro and PowerShell version (if relevant):

## Problem
What happened, and what did you expect?

## Reproduction
1.
2.

## Diagnostics
Attach relevant **sanitized** logs (e.g. `dmesg`, `journalctl -b`, `journalctl -b -1` after an unexpected restart, and `journalctl -b -u pb626-desktop.service`), exact error messages and USB VID:PID if relevant. For display issues, include refresh mode and whether a manual reset helps. For overnight freezes, include the last persistent soak sample and previous-boot journal if available. Remove network identifiers and any private data.

## Safety
- [ ] I checked the supported hardware and known limitations in the README and installation guide.
- [ ] I have a verified private factory backup if reporting an installation/restore issue (or this is a RAM-only issue).
- [ ] No raw dumps, CID, credentials, private calibration files or personal data are attached.
