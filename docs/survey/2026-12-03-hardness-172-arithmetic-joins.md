# Keep costly arithmetic guards in nested array reads

The ILP32 ReachSafety task hardness_kloop_100_1loop_file-172 proves a
property of one iteration. Vereda cd080df7 is the baseline because it was the
reference revision in the original SV-COMP performance comparison that flagged
this regression. A separate bisect identified 94771510 (#740) as the first
revision to exceed the 200 s limit on bound 1. The walk took 0.012 s there.

The first divergent array read in the historical bound-1 dumps is a read
of var_1_15. An outer choice writes other addresses and both sides reach
the same earlier array. Recovering the inner conditional value replaces a
word composed of array selects with a word ite. Its condition includes an
integer multiplication. Subsequent comparisons and choices can now carry
that condition into the property. Although both encodings are exact, the
memory join deliberately flushes costly arithmetic into arrays to avoid
bit-blasting it eagerly. The nested-read reconstruction can undo that
decision.

During its existing dry run, the term builder now declines reconstruction
when an inner guard contains the multiply, divide or remainder operations
recognized by the memory join heuristic. An ordinary array read remains
available. The store-read test checks the retained shape and asks Bitwuzla
to prove it equal to the conditional value.

## Measurements

The benchmark input and its ILP32 task definition come from revision
f3feef51 of the separate SV-Benchmarks repository. All three Vereda
builds used LLVM 23.1.6, camada 0.27, incremental BMC and the unreach-call
property. The baseline and patched timings are three alternating runs on
one core. Unpatched main was tested with a 200 s limit.

| Revision | Full verification wall times | Median |
| --- | --- | --- |
| Historical baseline cd080df7 | 6.07, 5.24, 5.84 s | 5.84 s |
| Main 5408b408 | timed out at 200 s | — |
| Main 5408b408 with guard check | 8.71, 7.60, 8.96 s | 8.71 s |

The patched median remains 2.87 s (49%) above the historical baseline.

The bound-1 dump on main shrinks from 42,716 to 41,187 bytes. On
hardness_kloop_25_1loop_file-163, the original #723 target, the
8,388-byte formula is byte-identical and both runs take 0.21 s.
Also rejecting arithmetic *values* in the inner branches solved file-172
quickly but changed file-163 back to a larger formula; the check is kept
on the guard alone.

Hardness 100/file-46 crossed the 200 s cutoff in one paired run (main timed
out, patched took 177.29 s). In another pair both finished, in 196.91 and
196.81 s respectively. These runs establish no repeatable file-46 speedup.
Hardness 50/file-76 timed out on both builds. The 32_floppy watch-list
case took 121.66 and 121.53 s. On 27_exStbFb the baseline timed out
and the candidate returned the expected VERIFICATION FAILED in 187.28 s,
gaining a correct result within the time limit.
