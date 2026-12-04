# Compact choices for opaque-call provenance

Issue #859 investigates field reads through pointers overwritten by bodyless
calls. Retaining such reads also exposes PR #838's indirect-call regression.
The first measurements below use main at fa9364a5. The deliverable is based
on main at 27c8f70e, after #843 and #851; its validation is recorded separately.
All builds use RelWithDebInfo, LLVM 23.1.6, camada 0.27 and mimalloc 3.7.0.

## Encoding

Memory::havocCall computes the objects an opaque call may hold, together
with a condition for each. Previously it introduced one fresh Boolean per
object and built a priority choice of their constant IDs, defaulting to
integer provenance. A pointer field read then carried these choices into
address recovery, memory arrays and bounds checks.

For N > 0 held objects, use one fresh bit-vector selector with
ceil(log2(N + 1)) bits. With none, keep constant integer provenance. Codes 1
through N select the corresponding object only where its
existing condition holds. Code zero, unused codes and unavailable choices
fall back to integer provenance. The guarded constant-ID arms remain, so
candidate discovery still sees private objects reached through stored
pointers. Nothing changes which objects the call holds or overwrites.

For any fixed assignment to the existing program terms, both encodings
produce exactly the same set: integer provenance plus the held IDs whose
conditions are true. Any old result has a corresponding selector code;
any new result is obtained by setting only the corresponding old Boolean,
or all Booleans false for integer provenance. The selector remains fresh
per call and shared across its writes, as the old choice was. No new
assumption, numerical threshold or object exclusion is introduced.

## Initial investigation on fa9364a5

The unchanged 26_exStbKey fixture takes 4.23 seconds here. In getRCInput,
adding an observable magic-field read immediately before WaitForEvent
raises this to 15.62 seconds. Comparing WaitForEvent with null as data
instead raises it to 18.43 seconds. The program's DirectFB interfaces are
opaque and this is a KNOWNBUG fixture; these failures are not evidence of
an actual application defect.

The selector alone reduces those three runs to 2.11, 4.01 and 4.41 seconds.
Two additional opposite-order pairs confirm the field-read differences.
Three-run medians on this shared host are:

| Added read | Main wall s | Selector wall s | Main RSS KiB | Selector KiB |
| --- | ---: | ---: | ---: | ---: |
| magic field | 15.62 | 4.41 | 434380 | 308840 |
| callback field | 18.43 | 5.01 | 441252 | 308268 |

Median CPU times are 15.56/4.32 and 18.29/4.98 seconds. All return FAILED.
These are local measurements, not independent benchmark-box or CI results.
Timed pairs use the same physical core, alternating order, a 200-second
wall cap and 6 GB address-space cap, with no own build or suite running.

On the callback-field reproducer at fixed unwind 2, the SMT dump has 1676
havoc-provenance Boolean declarations on main. The selector uses eight
bit-vector declarations, totaling 60 bits. All declarations drop from 2004
to 335. Formula size decreases from 1212375 to 1135245 bytes. Both have
427 bvule operations: this gain does not come from dropping address-range
checks. Raw CPU samples point at CaDiCaL propagation and elimination;
source-level symbolization stalled, so they do not attribute individual
SMT comparisons. Formula ablation and repeated timings are the evidence
for changing the provenance choice representation.

## Correctness coverage

The memory-stage unit checks ILP32 and LP64 with 0, 1, 2, 3, 7, 8 and 17
held objects. It proves the result stays in its allowed domain, each
available target remains reachable, unavailable private targets cannot
appear, and unrelated objects stay excluded. It also checks the compact
selector width, exclusivity of arms and default integer codes. The same
unit linked against main's library fails its selector-shape assertion.

## Limits and rejected alternatives

An independent extension of aligned address recovery handles objects whose
size equals alignment. It improves the initial magic-field read to 9.32
seconds and callback read to 14.72 seconds, with solver-equivalence tests
passing. It is not included here; #861 tracks validation on top of this
change.

The main-only result does not unblock #838. On a scratch integration with
fa9364a5, #838's current encoding takes 92.59/91.09 seconds; adding the
selector takes 122.52/122.92 seconds. Removing its symbolic target-validity
assumption still takes 104.21/111.01 seconds. These variants retain FAILED.
Neither the selector nor that pruning change alone resolves the full
indirect-call regression. The pruning experiment is not retained. Keep
#838 blocked and track that remaining work in #824 and #859.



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
| P05/40+ring02 | 112.14 | 112.75 | -3.5% |
| P05/41+ring01 | 102.51 | 101.72 | +0.8% |
| P05/44+ring02 | 110.18 | 104.1 | +0.9% |
| P05/47+ring01 | 115.77 | 117.53 | -1.2% |
| gcd1+newton2_5 | 116.29 | 116.39 | +8.7% |
| gcd1+newton3_5 | 118.48 | 114.43 | +0.2% |
| gcd2+newton3_7 | 112.2 | 113.89 | -1.2% |
| coral20 | 113.51 | 113.47 | +1.8% |
| hardness100/46 | 1.54 | 1.59 | +0.0% |
| hardness50/76 | 1.13 | 1.08 | +0.6% |
| lazyMod/brp2.4 | 124.35 | 124.9 | -0.2% |
| log5 | 124.0 | 117.14 | +1.3% |
| poly8 | 116.6 | 107.21 | -0.7% |
| softmax7 | 122.21 | 121.19 | -0.1% |
| cs_fib_longer | 88.65 | 90.37 | -1.6% |
| hardness100/172 | 8.47 | 8.5 | -1.6% |
| Fermat20 | 89.9 | 89.1 | +0.5% |
| uthash | 106.87 | 104.88 | +1.9% |

These reviewed pairs total 1684.80/1660.24 CPU seconds, a
-1.46% change. Maximum increases in this table are 3.25% CPU and
8.69% RSS. All eighteen verdicts agree. This does not establish a broad
speedup; CI remains the separate no-regression gate.

On current main, opposite-order magic-field pairs take 16.72/16.73
seconds against 4.61/4.71 with the change. Callback-field pairs take
19.13/19.83 against 5.31/5.21 seconds. All return FAILED. The fresh
current-main integration with #838 still takes 126.93 seconds, including
99.97 seconds solving bound 2, so #838 remains blocked. This PR addresses
the main-only retained-data-read cost, not the complete call-target cost.

The current-main Vereda suite completes 1618 selections with zero
failures and one existing skip. The imported sample completes 934
selections, including expected skips, with zero failures. The additional
seven-test watchlist retains all verdicts. CPU seconds, main/change:

| Test | Main | Change |
| --- | ---: | ---: |
| 32_floppy | 63.43 | 56.73 |
| 27_exStbFb | 95.26 | 94.92 |
| 33_s3_srvr_blast_04 | 149.57 | 147.05 |
| 11_cars | 24.29 | 24.19 |
| lib_glob | 16.67 | 17.23 |
| lib_glob_append | 5.85 | 5.85 |
| 26_exStbKey | 3.65 | 2.64 |

Follow-up issues: #824, #859, #861.
