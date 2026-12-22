# Sharing array dispatch across symbolic byte spans

For a pointer to one of several arrays, advancing a byte changes the
offset and keeps the object. Cache candidates by that object, retaining
whole pointer choices when traversal must open their arms. The existing
invalidation paths still handle changes to provenance and integer origins.

When every candidate has separate arrays, fold the bytes in order
into each candidate and guard its final arrays once. In a mixed
dispatch, keep the byte guards and update shared memory unconditionally
at the full pointer. Known bytes, split pointers and field
routing use their existing paths. A load or copy can dispatch arrays
once for the duration of a read when their index and element layouts
agree. Offset indexing needs separate storage for every candidate.

Hoisting the guards alone can hide store forwarding. On a read with
the same selector, a candidate guarded by its own object equality
provides the updated array on that arm. Use this simplification only
for a complete separate dispatch without object zero. Unknown selectors
include zero in their candidates. Pull identical outer stores over
the dispatch in their original order, stopping at the first mismatch
or old array. This lets the term builder forward the common bytes.
The operation applies independently to data and provenance.

## Matched runs

I used Release builds at 2d7392d81 and with this change, LLVM 23,
explicit binaries, a 4 GiB address-space limit and an external 70 s
wall limit. Wall seconds below include the front end and clang, with
two runs on a shared host. User instructions come from perf stat.

The synthetic cases use the table pattern in mem_symbolic_span.c.
Use N static arrays of 1024 unsigned long long elements and a local
table of their pointers. Take independent nondeterministic unsigned
values k masked by N-1, idx masked by 127 and x widened to unsigned
long long. For i from 0 through 127 store x+i at table[k][idx+i].
In the each-write variant check immediately for inequality and call
reach_error on mismatch. Both variants check the final element at
idx+127 against x+127 after the loop. Use -m64 --unwind 129
--property unreach-call. All completed runs gave SUCCESSFUL.

| Checks | Arrays | Main wall (s) | Changed wall (s) | User instructions, billions (main → changed) |
|---|---:|---:|---:|---:|
| Each write and last | 2 | 29.77, 32.06 | 12.32, 7.51 | 53.78 → 17.61 |
| Each write and last | 8 | timeout twice | 5.81, 1.20 | incomplete → 4.04 |
| Each write and last | 32 | timeout twice | 6.71, 2.21 | incomplete → 6.46 |
| Last | 2 | 0.40, 0.41 | 4.91, 0.30 | 0.45 → 0.39 |
| Last | 8 | 1.11, 1.11 | 1.20, 1.10 | 2.67 → 3.36 |
| Last | 32 | 4.72, 4.31 | 1.70, 1.80 | 10.63 → 5.40 |

There was considerable launch variation. The 4.91 s outlier spent
0.040 s walking and 0.093 s solving. For eight arrays and the last
check alone user instructions rose from 2.67 billion on main to 3.36 billion
on the PR. The solver did more work, taking 0.87–0.89 s instead of
0.78–0.82 s. Peak memory fell from 74–77 to 65 MiB. With 32 arrays
the last-check variant fell from about 153 to 107 MiB.

The -m64 controls kept their verdicts. The imported 27_exStbFb.c
still failed verification (6.79 → 6.80 billion instructions) and
23_picosat-846_01 with its two companion sources and --max-k-step 2
remained UNKNOWN (about 34.19 billion on both). Its wall times were
14.24 and 13.75 s on main, 14.65 and 12.96 s here. Both runs of
mem_symbolic_separate and its failing twin retained their verdicts
and used about 257 and 239 million instructions respectively on
both binaries. The LDV vmwgfx main3
SMT dump at unwind 1 with unwinding assertions disabled took 79.3 →
76.9 billion instructions. This measures encoding only.

The focused suite covers memory, field layouts, object partitioning,
pointers, copies and forwarding. Direct memory tests exercise both
pointer widths, mixed layouts, unaligned spans, overlapping copies,
fills, untouched arrays and pointer provenance.

## Mixed shared and separate arrays

In the original implementation the CI bench on incremental-26 reported
43.49 → 62.17 s wall and 37.84 → 51.57 s solve. A local trace through
bound 8 found that all 380 symbolic writes had a shared fallback.
That backing takes unconditional stores. Hoisting guards on just the
separate arms changed the solver's array structure without exposing
a common store sequence across the dispatch.

For these mixed targets, keep the same byte-level choices and term
creation order as individual writes, reusing the candidate list and
guards. A direct test compares the resulting arrays with eight byte
stores at a symbolic offset. It failed with the original change and
passed with the correction at both pointer widths.

With CI base 50234438d and local LLVM 23.1.6, all four SMT dumps for
the base and inductive steps at bounds 1 and 8 were byte-identical
between base and correction. The first inductive solve took 15.9 s
on base, 40.6 s before the correction and 14.0 s after it. These are
phase times only.

With the full test flags and a 300 s external limit both binaries
returned FAILED and peaked at 910 MB. Wall time was 135.94 s on base
and 143.01 s after the correction, a 5.2% increase on the shared host.
User instructions were 298.29 and 298.21 billion respectively. The
8- and 32-array each-write controls still verified successfully in
1.64 and 3.00 s end to end.

Follow-up issues: none
