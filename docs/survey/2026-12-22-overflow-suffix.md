# Stop sequential overflow walks after the last possible check

In uthash FNV nondet_test4-3 the insertion loop can trigger signed
arithmetic or invalid-shift checks. Two later traversals assert a key
range and dismantle the tables. Neither can reach an overflow check.
At bound three the solver was deciding whether the later loops needed
another iteration. In the earlier diagnosis the fixed-bound nine dump
contained 44,703 ite, 13,528 store and 5,883 select expressions, with
solver propagation dominating the timed run. See the
[history measurement](2026-12-22-heap-history-after-retirement.md).

An early diagnostic physically removed the trailing operations from a
scratch input. That reached bound 255 but ran out of memory solving it,
so only 127 had completed. All measurements below use the full original
inputs. No source edits, bound changes or solver time limits enter the
implementation.

## Why this preserves checks

The IR pass shares the driver's conservative set of possible sanitizer
sites. It propagates those sites backwards to every direct caller and
marks every predecessor of a relevant block in the entry function.
Recursion among helper functions is handled by a visited set. If a loop
cannot reach any site, the entry can return on a path leaving the marked
region. Every path to a check stays in the original region, with all the
same operations, branches and callees. An omitted write cannot influence
a check. Only the entry changes and its return value has no caller.

This reasoning requires a closed sequential execution. Indirect calls,
opaque external calls, callback registration, inline assembly, nonlocal
transfers and code that runs at load or teardown prevent the rewrite.
A modeled C operation with a body is inspected as a definition. The
driver excludes threaded programs including their sequential proof
copies, other properties, invariant markers and custom loop bounds.
When no cycle disappears the original CFG stays intact.

## Measurements

Release builds against 8b7577fd0 with LLVM 23.1.6, two logical CPUs per
task, a 60-second wall limit and 6 GiB of address space. The wrapper
ran no-overflow with incremental BMC and k-induction on each task's YAML
input and data model. The 48 uthash no-overflow entries from the gap
list overlap the separate lists of 69 unresolved and 44 solved nightly
history tasks. The union has 124 tasks. All expect TRUE.

The first pass redirected every edge leaving the marked region.
This erased the explicit exit on allocation failure in test7. The
walker's failureExits optimization no longer applied and the extra
symbols stopped concrete unrolling. Four previously solved controls
timed out. The final pass computes a second backwards closure from
check-free cycles, stopping at marked blocks. It redirects edges only
into that closure, leaving the immediate failure exits intact. This
also restored incremental resumption on FNV.

| List | TRUE both | Timeout both | Total main (s) | Total patch (s) |
| --- | ---: | ---: | ---: | ---: |
| uthash | 12 | 36 | 2170.06 | 2173.42 |
| History solved | 44 | 0 | 20.50 | 23.43 |
| History unresolved | 16 | 53 | 3198.98 | 3199.58 |
| Distinct tasks | 60 | 64 | 3881.29 | 3885.48 |

Neither version gave a wrong verdict. All four test7 controls proved at
three on the final version. Among the 36 uthash timeouts, 20 completed
a deeper bound and 16 stopped at the same depth. All 12 nondet_test4
inputs completed 255 or 511. None reached a new verdict.

I checked the prepared IR of all 124 tasks. The pass changed 63 modules,
and LLVM verification passed on all 63. Of the 31 timeouts in this
subset, 20 got deeper and 11 were unchanged. Among the timeouts outside
the rewrite, five gained depth and one lost depth (rec_malloc_ex2,
47 to 45), so I exclude those differences from the gain. Both binaries
here predate the historical observations change in #2429.

For timeouts, depth is the last base case whose solver completed and
reported an open cut. The next started bound does not count. Sample
RSS comes from GNU time and includes walking the unfinished bound.

| uthash task | Depth main | Depth patched | Next started | RSS main (MiB) | RSS patched (MiB) |
| --- | ---: | ---: | ---: | ---: | ---: |
| FNV_nondet_test4-3 | 1 | 511 | 1023 | 498 | 3996 |
| SAX_nondet_test4-3 | 1 | 511 | 1023 | 491 | 4020 |
| JEN_nondet_test4-1 | 7 | 511 | 1023 | 514 | 4199 |
| SFH_nondet_test2-2 | 1 | 3 | 5 | 493 | 452 |

A second comparison stopped at matching completed bounds. At one the
FNV case took 0.30 vs 0.40 seconds with 51.8 vs 53.6 MiB RSS. SAX took
0.30 vs 0.40 seconds with 51.8 vs 53.6 MiB. SFH took 0.40 vs 0.30
seconds with 51.8 MiB in both. At seven JEN took 1.60 vs 0.50 seconds
with 122.8 vs 52.4 MiB.

On FNV the four sanitizer trap calls remain. Resuming the walk at 255
took 10.978 seconds and solving took 0.006 seconds. At 511 the walk took
40.911 seconds and the solver 0.013 seconds. The 60-second run timed
out walking 1023. This moves the bottleneck to building and retaining
the prefix. Peak memory at the full time limit grows markedly, so a
smaller memory budget may stop the walk earlier.

## Controls

The positive regression needs only the complete base case at bound one.
False regressions keep the check in a helper, a function pointer call,
a worker, and a branch returned to by longjmp. Each runs at both pointer
widths. An additional atexit control retained the invalid shift in the
registered callback.

The k-induction subset had 1,686 passes, 11 skips and no failures in
131.94 seconds.

Follow-up issues: none.
