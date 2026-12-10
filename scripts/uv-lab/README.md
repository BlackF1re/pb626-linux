# PB626 UV Lab v2 (Windows, RAM only)

No native image, installer or eMMC access. Both MMC controllers disabled in the lab DTB, ordinary native OPP table unchanged. Includes pinned portable Python and PySerial. Close PuTTY, fully charge battery and keep USB port/cable fixed. Cold FEL (Menu + USB), from kit:
```powershell
.\host\python\python.exe -B .\pb626-uv-lab.py run
```
Auto-detects ACM; use --port COMx if necessary. If interrupted, rerun run after a cold power cycle. In an uninterrupted interactive run the script prompts for cold FEL after transport loss and continues; classify as hang only if verified, retry for transport errors. A stale .lock after a hard host crash may be removed only after confirming no instance remains. Never retry SPL without a cold cycle.

JSON is authoritative, CSV is a derived summary, log contains stages and raw samples. Each point is journaled before voltage change. v1 SHA-only results are not promoted to mixed-workload passes; known 696/720 MHz 1000 mV hangs seed the high-frequency floor. Search descending 25 mV, global adaptive floor rises after a confirmed failure; 700 mV is the regulator limit, not a CPU safe voltage. A point at the adaptive floor is censored, not a measured silicon minimum. Two nominal anchors allow testing all 18 OPPs including 408/432. Each test restores nominal before return. No persistent voltage writes; no suspend.

4 SHA-256 passes over 8 MiB, random RAM digest, verified integer/branch, NEON, VFP and 4 MiB permuted memory stress, plus 3 anchor transitions on scan; nominal/confirmation: 30 s mixed stress, 12 transitions, idle/load USB ADC samples. Candidate +25 mV, raised if confirmation fails. Timing repeat >2% (at least 30 ms). Not a guarantee of normal OS, temperature, battery, sleep or endurance stability; validate those separately. Power samples are raw USB input, not CPU power; charging and noisy samples limit interpretation. Low-frequency 120/240/336 MHz and sleep experiments are separate.

Prior physical results #113: 408–672 MHz passed 1000 mV; 696/720 passed 1025 and hung at 1000; 696/1050 confirmed, 720/1050 not yet confirmed. Do not import old JSON into v2.
