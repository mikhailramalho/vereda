# Recover choices of floating-point inputs (#1382)

I joined the unreach-call XML results of Vereda run 48519044651 with ESBMC
run 48052252562 by YAML basename and kept Vereda timeouts with a correct
ESBMC answer. Of the 72 Vereda logs, 41 end solving the base and 31 solving
the inductive step. ESBMC reports 70 inductive proofs at k = 3 and two
forward-condition proofs at k = 1. For example, on functionizing file-104,
ESBMC uses Bitwuzla 0.9.0 and simplifies three verification conditions to
one in its last query, taking 0.418 s in the decision procedure. These logs
do not isolate an ESBMC rewrite responsible for the difference.

I ran those same 72 inputs locally from sv-benchmarks eb5dbd4c2 with
LLVM 23, Release, -m32 --property unreach-call --incremental-bmc
--k-induction and a 60 s wall limit on CPUs 20–29. Up to ten tasks ran at
once. Times are single verifier totals on shared cores.

| Build | Proved | Timed out |
| --- | ---: | ---: |
| c7b49cb43 | 63 | 9 |
| With input sharing | 71 | 1 |

All nine baseline misses are in codemodifications_functionizing. Eight
recover at k = 1. The integer-only file-86 still reaches the k = 2 base
solve without a proof within budget. No previously proved task was lost.

| File | Baseline | Patched seconds |
| --- | --- | ---: |
| 43 | timeout | 0.864 |
| 60 | timeout | 2.115 |
| 62 | timeout | 7.913 |
| 88 | timeout | 5.729 |
| 90 | timeout | 0.728 |
| 104 | timeout | 0.731 |
| 121 | timeout | 5.776 |
| 126 | timeout | 2.789 |

In file-104 the baseline prepares IR in 0.011 s and walks in 0.005 s,
then stalls in the base solver. One addition consumes a choice between
native floating-point inputs. The property adds the same operands after
choosing between their bit patterns and converting back. The base SMT
dump has five fp.add occurrences before and three after sharing the
inputs. The patched base and step solve in 0.284 and 0.356 seconds.

A lookup requiring an already interned identical choice missed these
cases. Instead, the encoder uses the two recorded round trips for the same
floating-point semantics. On either branch the selected bits decode to
that branch's input, including native NaN. This makes no assumption about
NaN payload preservation in the reverse direction. The bit-vector float
encoding bypasses the fold.

The wider experiment in #1474 also distributed conversion over computed
values, which slowed lib_sinf_false. Restricting recovery to symbols
leaves its k = 1 SMT dump byte-identical. Both sine tests passed. The
295 vereda tests matching float, fp_ or _fp passed, including symbolic
binary32 and binary64 checks against the original conversion.

Follow-up issues: #1984 (integer-only file-86).
