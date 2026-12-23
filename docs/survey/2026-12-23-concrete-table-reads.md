# Recover concrete bytes from long store chains

A concrete neural-network input still left most of the weights symbolic
in the formula. The bounded store walk could stop before finding a
constant index. The resulting array selects kept the floating-point
operations alive. In a six-second user-cycle sample of the original
poly_32_32_thresh_3_unsafe run, Bitwuzla node interning and AIG table
lookup accounted for 9.4% and 5.2% of samples respectively.

For a separate byte array, if the select still reads from a concrete
store prefix at the same constant index, use the existing pointer-table
byte index on that residual array. A symbolic store hides earlier bytes
and the default. The provenance query is independent and unchanged.
This takes no assumptions about the source language, input or table
contents and leaves the general select walk's budget alone.

## Formula

I fixed the nondeterministic float in poly_32_32_thresh_3_unsafe to
2.9f to isolate a concrete probe and dumped the formula with
`-m32 --property unreach-call --unwind 384 --no-summarize-array-loops --dump-smt-only`.

| Measure | d38c9237c | Patched |
|---|---:|---:|
| SMT bytes | 737586 | 7402 |
| select | 3853 | 13 |
| store | 3523 | 0 |
| fp.mul | 1008 | 0 |

## End-to-end results

All verdict runs used the original unmodified tasks with the SV-COMP
wrapper, unreach-call, the YAML architecture, two CPUs and 60 s wall
time. Runs shared a machine, so small timing differences are noisy.
The ten evenly spaced neural-networks FALSE misses from nightly
51246839611 all timed out on d38c9237c with plain incremental BMC and
with k-induction. With the patch, three of those ten gave correct FALSE
answers under k-induction. The other seven timed out.

Across all 46 nightly misses the patched induction run gave 21 correct
FALSE verdicts, 25 timeouts and zero wrong answers. The 21 successful
runs took 0.68 to 5.32 s each, median 1.15 s. For every result I replayed
the reported input using GCC with `-m32 -msse2 -mfpmath=sse -ffp-contract=off`
and a definition of the nondeterministic float function returning that
input. All 21 executions reached the source assertion. The 16x16x16x16
cases now finish the concrete probes but still time out in the first
symbolic base solve. Probe scheduling was unchanged.

The direct memory test checks 32- and 64-bit offsets and full pointers,
a default byte, and a symbolic store between concrete writes. The
focused floating-point, array, memory, table and provenance run passed
769 tests with two skips.

Follow-up issues: none
