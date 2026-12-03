# CPU-only E Ink renderer benchmark

The experiment builds both transition representations using the release
optimization and hardening flags, including the 4 KiB ELF segment layout.
Every test runs in both builds. The amd64 job additionally measures
synthetic CPU preparation time. The armhf job runs exact tests in QEMU
and uploads the executables for the actual book, not emulated timings.

Download the armhf artifact, transfer the three test files to a private
temporary directory on the book, make the two test executables executable
and run sh run-epd-bench.sh > results.csv. No access to video0 or output
to the physical panel is needed. This is a CPU load, so match temperature,
governor and other workload. Compare medians per pattern and render style.
Pattern 0 is narrow spans, 1 full repeating patterns, 2 full varied
transitions. Styles 0/1/2 are scalar/staged/indexed. Compare these results
with actual optical, queue and ACK latency tests on the production worker.
The executable test BSS includes fixture buffers; it is not the worker PSS.
