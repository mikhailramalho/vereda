# Count observed and hidden layout pairs before trying exact order

[Survey #2322](https://github.com/mikhailramalho/vereda/pull/2322)
traced the framebuffer slowdown to #2229. It identified 17 observed
and 20 hidden address ranges at the last bound. The full formula
contains 476 separation constraints for those ranges. The earlier
[chain heuristic](2026-12-20-deferred-free-order.md) counts only
observed ranges. A 64-bit query with 17 observed ranges therefore
starts by emitting all 476 constraints.

## Decision

Before the sorted runs start, each of the n observed ranges is compared
to each of the h hidden ranges and to every other observed range once.
Hidden ranges are already ordered. Estimate the number of pairs visited
by reserveRange as n × h + n × (n − 1) / 2. This counts work before
individual guards fold. Reuse the existing pointer-width budget, now
applied to pair comparisons. Keep trying the chain whenever the observed
count alone reaches the sorted-run threshold. Two observed addresses
and three hidden ones require seven pairs, so those small queries still
start in exact order.

In a diagnostic build the first query on 27_exStbFb had 16 observed
ranges and 20 hidden ones, or 440 comparisons. The last had 476.
This explains why counting observed ranges alone missed the cost.
The estimate takes constant time and uses the same state after rollback.

The change affects only which order the existing solver tries first.
A chain model satisfies every separation, including the hidden padding
and the special case of an empty observed range. A proof still needs
the exact order. The existing release mechanism retracts the chain
and checks every deferred range. No order constraint becomes permanent.
The new unit places a reverse adjacent pair across a hidden chain,
checks that the chain cannot realize it, then releases the chain and
accepts that same pair while rejecting overlap with a hidden address.
It repeats the check after rollback on both pointer widths.

## Measurements

Following #2322, use the default checks on the two C sources and
incremental unreach-call at -m32 on array_4. Run serially on CPU 10
with explicit frontend, binary and Clang paths. Check each revision
banner. Use RelWithDebInfo builds with LLVM 23.1.6, Bitwuzla, camada
and mimalloc. Count instructions in user mode including the front end
with perf stat. The host was shared, and some compilation and tests
overlapped the first trials. Use the paired measurements from this
session for timing comparisons.

On the original checkout at 030a2adbe, four alternating triplets gave
a median of 5.545 seconds on main and 3.234 with the change, against
3.793 on cbb9ed60d. Peak memory fell from 374 MB to 192 MB against
203 MB on cbb9ed60d. User instructions fell from 11.853 to 6.783
billion, against 7.938 billion on cbb9ed60d. Array totals were 9.848,
9.968 and 10.027 seconds respectively.

### Recheck with #2302 and #2305

The [raw trials](2026-12-21-mixed-layout-pairs.csv) label cbb9ed60d
as old. The initial series compares main (030a2adbe) to patch (e0cec3a84).
The layout series compares current (85f2a2aba) to patch (702f9eea9).
Run old, current, patch on even trials and reverse that order on odd
trials, four times for each short input and twice for floppy. Times
are independent medians in seconds, summing walk and solve lines across
all bounds per invocation. Total uses the reported Vereda time. Peak
memory is in MB and instructions in billions.

| Input | Commit | Walk | Solve | Total | Peak MB | Instructions |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| 27_exStbFb | cbb9ed60d | 1.169 | 2.535 | 3.732 | 203 | 8.006 |
| 27_exStbFb | 85f2a2aba | 1.000 | 4.578 | 5.628 | 372 | 11.863 |
| 27_exStbFb | 702f9eea9 | 0.987 | 2.096 | 3.139 | 192 | 6.788 |
| array_4 | cbb9ed60d | 0.794 | 9.008 | 9.924 | 73 | 19.278 |
| array_4 | 85f2a2aba | 0.784 | 8.666 | 9.568 | 74 | 19.149 |
| array_4 | 702f9eea9 | 0.800 | 8.759 | 9.668 | 74 | 19.162 |
| 32_floppy | cbb9ed60d | 46.803 | 151.094 | 198.161 | 1855 | 437.141 |
| 32_floppy | 85f2a2aba | 21.709 | 199.981 | 221.959 | 1274 | 462.407 |
| 32_floppy | 702f9eea9 | 21.841 | 203.840 | 225.944 | 1266 | 462.398 |

All framebuffer runs found the bounds violation at line 4218. The
median total fell by 44% and peak memory by 48% from 85f2a2aba. All
array proofs reached bound 1025, with total time up 1.0%. All floppy
runs found the null dereference in DriverEntry at line 2155. Its
total time rose 1.8% with nearly identical instruction counts. The
layout change alone leaves the floppy regression in place.

Two alternating framebuffer pairs with the solver change in c34455ca
applied locally (solver series, combined) kept the gain. The median
with layout alone was 3.218 s and 6.792 billion instructions, against
3.180 s and 6.782 billion with both changes. Every run found the
same bounds violation.

The earlier chain survey recorded a slowdown on thread_handle_guarded_array
when deferring small layouts. Two alternating pairs on the default
width with the unreach-call property (guard series) all proved the
program. Times were 12.37–12.44 s on 85f2a2aba and 12.10–12.15 s
with the patch.

The focused CTest selection covering address order, one-past pointers,
layout, term folding, guarded thread handles and csmith04 passed 117
tests. Both variants of layout_onepast_deref_loaded_fail were skipped
as expected.

Follow-up issues: none
