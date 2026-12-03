# Keep arithmetic guards out of reconstructed byte choices

The ILP32 ReachSafety task hardness_kloop_100_1loop_file-172 proves a
property of one iteration. With camada 0.27 and LLVM 23.1.6, the parent
of #740 (7a390374) solves its first bound in 4.59 s. The next commit
(94771510) exceeds 200 s on the same bound after a walk of 0.012 s.
Main at 5408b408 also exceeds 200 s.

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

With the SV-COMP fixture from f3feef51, incremental BMC, and the
unreach-call property, three alternating runs on one core gave:

| Revision | Full verification wall times | Median |
| --- | --- | --- |
| Historical baseline cd080df7 | 6.07, 5.24, 5.84 s | 5.84 s |
| Main 5408b408 with guard check | 8.71, 7.60, 8.96 s | 8.71 s |

The bound-1 dump on main shrinks from 42,716 to 41,187 bytes. On
hardness_kloop_25_1loop_file-163, the original #723 target, the
8,388-byte formula is byte-identical and both runs take 0.21 s.
Also rejecting arithmetic *values* in the inner branches solved file-172
quickly but changed file-163 back to a larger formula; the check is kept
on the guard alone.

Two neighboring hardness tasks run concurrently with the same 200 s
limit showed no material change: 100/file-46 took 196.91 and 196.81 s;
50/file-76 reached the limit in both builds. The 32_floppy watch-list
case took 121.66 and 121.53 s. On 27_exStbFb the baseline timed out
and the candidate reported FAILED in 187.28 s. This single cutoff crossing
does not establish a stable speedup on that task.
