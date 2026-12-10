# PB626 UV Lab v3 (Windows, RAM only)
Both MMC controllers disabled; native image and OPP table unchanged. Close PuTTY. Cold FEL (Menu + USB), from kit:
```powershell
.\host\python\python.exe -B .\pb626-uv-lab.py run
```
Press any key after entering cold FEL; Esc/Ctrl+C stops. Never repeat SPL without cold cycle. ACM auto-detected; --port COMx overrides. If interrupted, one cold FEL prompt, then H confirmed hang, K observed kernel Oops, R transport retry, Q stop. A captured kernel fault is classified automatically; silence/panic without evidence is not. panic_on_oops=1, panic=0 in lab only. No further trial after kernel fault until cold reboot.

Copy pb626-uv-v2.json from build 114b2c1 into new kit to resume. Copy .log as well if desired. Automatic exact-revision migration backs up old JSON, retains completed candidates and voltage passes, remeasures short nominal timing only for incomplete frequencies. For the reported pending 480 MHz / 875 mV with kernel Oops, choose K. JSON authoritative; CSV derived; LOG full serial lines and diagnostic dmesg on returned failure. Stale .lock can be removed only if no process remains.

Fast baseline and scans: 2 SHA-256 passes over 8 MiB, random RAM digest, 3 s checked mixed stress (integer, branches, NEON, VFP, 4 MiB memory), 3 transitions. Confirmation: 30 s and 12 transitions. Start from previous lowest pass +25 mV, constrained by adaptive floor; if predicted point fails, bracket between failed point and known passing nominal, then refine on 25 mV grid. Never test below known failed point. 696+ MHz floor at least 1025 mV. Candidate +25 mV, increase on confirmation failure; timing anomaly logged and not treated as instability. Lower bound at adaptive floor is censored, not measured minimum. Confirmed old v2 points used stronger four-hash test; v3 baseline shorter.

Power telemetry separate, optional after calibration:
```powershell
.\host\python\python.exe -B .\pb626-uv-lab.py run --measure-power
```
Measures nominal and candidate, 10 idle and 20 load samples. USB power is not CPU rail power; charging and noise limit inference. No real OS workload/suspend or endurance guarantee. 700 mV is regulator limit, not safe CPU voltage.
