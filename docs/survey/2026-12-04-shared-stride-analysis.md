# Classify shared-stride bytes and arithmetic together

PR #843, merged as 26a0dec7, retains simple byte choices whose arithmetic
is confined to shared stride guards. Its memory join first asked
Terms::arithmetic about a value, then walked it again in guardStrides to
classify that arithmetic. Both cached immutable DAGs, but their first
walks still overlapped.

The new change is based independently on main at 27c8f70e, including #843
and #851. It does not claim the earlier PR's glob speedup as its own.

## Change

The shared-stride classifier now also records whether any multiplication,
division or remainder occurs outside array reads, including inside an ITE
guard. The memory merge obtains both answers in one traversal per value.
The arithmetic flag propagates independently of the stricter value/guard
classification, so allowing a stride inside a guard cannot erase its
presence from the ordinary arithmetic summary.

Nonlinear roots still stop immediately. A rejected arithmetic-bearing
first arm skips the second arm and join guard. Standalone arithmetic
queries keep their existing early-exit implementation and can reuse the
Boolean summary cached by a completed shared-stride classification.
Array selects remain opaque in both analyses. The cache fields, term
construction and decision about which objects flush are unchanged.

The unit compares the combined arithmetic answer against an independent
arithmetic query made first. It covers constants, symbolic values, stride
and nonlinear products, guards, complex choices, opaque array reads and
both pointer widths. Existing solver proofs still check cached, flushed
and snapshot pointer loads and their provenance.



## Validation against current main

Baseline: 27c8f70efc6146ad42be17bfd24335d18d8d109f. Each candidate is
independent of the other. Builds and regression suites run on assigned
CPUs 20-39 and 60-79, at most ten workers per build or suite. Timings
start only after those jobs finish.

The first 17 tasks use SV-Benchmarks f3feef51, their YAML data models
and unreach-call. Uthash uses the same revision's preprocessed fixture,
restored from Git after its old temporary copy was removed, with default
host width and --unlimited-k-steps. Each arm has a 200-second wall cap
and 6 GB address-space cap. Three-way runs rotate candidate order on one
physical core per task, using ten workers on CPUs 20-29.

The loaded-host screen has three cutoff-affected cases: poly8, softmax7
and cs_fib_longer. Their incomplete process accounting is excluded from
CPU totals. These tasks and flagged time/memory comparisons were rerun
on CPUs 31-39, reversing order. Every repeated verdict matches and every
run completes below its cap. Initial 5-7% time increases shrink below 2%;
the flagged 10-14% memory increases reverse or shrink below 2%.

The table uses complete confirmation pairs when available, otherwise the
initial complete pair. Both observations remain part of the investigation;
this protocol is not a claim that the shared machine is noise-free. RSS
is the peak process resident memory, and CPU includes compilation.

| Task | Main CPU s | Change CPU s | RSS delta |
| --- | ---: | ---: | ---: |
| P05/40+ring02 | 112.88 | 111.56 | +6.9% |
| P05/41+ring01 | 102.67 | 103.36 | -2.5% |
| P05/44+ring02 | 110.18 | 103.9 | +0.1% |
| P05/47+ring01 | 112.29 | 112.8 | +0.2% |
| gcd1+newton2_5 | 118.53 | 119.93 | -6.6% |
| gcd1+newton3_5 | 118.48 | 114.07 | -1.1% |
| gcd2+newton3_7 | 113.11 | 113.01 | +0.6% |
| coral20 | 113.51 | 117.36 | +1.7% |
| hardness100/46 | 1.54 | 1.6 | +0.1% |
| hardness50/76 | 1.13 | 1.06 | +0.5% |
| lazyMod/brp2.4 | 124.35 | 129.08 | -0.2% |
| log5 | 124.0 | 118.43 | -0.4% |
| poly8 | 116.6 | 116.77 | -0.4% |
| softmax7 | 122.21 | 107.69 | +7.4% |
| cs_fib_longer | 88.65 | 89.44 | -2.3% |
| hardness100/172 | 8.47 | 8.5 | -0.0% |
| Fermat20 | 89.9 | 90.92 | -0.1% |
| uthash | 107.0 | 104.71 | -1.1% |

These reviewed pairs total 1685.50/1664.19 CPU seconds, a
-1.26% change. Maximum increases in this table are 3.90% CPU and
7.45% RSS. All eighteen verdicts agree. This does not establish a broad
speedup; CI remains the separate no-regression gate.

The current-main Vereda suite completes 1617 selections with zero
failures and one existing skip. The imported sample completes 934
selections, including expected skips, with zero failures. Strengthening the
array-read test to hide multiplication in its index is followed by a
successful focused rerun. An initial mixed-width test construction error
was corrected before the successful suite, without production changes.

SMT dumps are byte-identical for lib_glob at bound 3, lib_glob_append at
bound 2, and framebuffer, floppy, s3 and cars at bound 2. The seven-test
watchlist retains every verdict. Main/change CPU seconds are 63.43/64.41
for floppy, 95.26/96.87 for framebuffer, 149.57/136.72 for s3,
24.29/24.04 for cars, 16.67/16.88 for glob, 5.85/5.88 for append and
3.65/3.61 for key. No extra solver speedup is claimed for this cleanup.

Related issue: #745; merged implementation: #843.
