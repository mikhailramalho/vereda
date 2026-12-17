# Excluding error calls independently of heap history (#1373)

On main 853b3bc54, I took the first 100 tasks after sorting the YAML paths
in SV-Benchmarks eb5dbd4c c/ldv-linux-3.4-simple, retaining the 1,001 TRUE
unreach-call tasks and shuffling with Python random.Random(1373). This
samples the current family independently of the older CI comparison.

I ran vereda.py on each .i with LLVM 23.1.6, the unreach-call property file,
--incremental-bmc and --max-k-step 4. Ten workers had 4,000 MiB of address
space per task and an eight-second wall limit including compilation.

| Configuration | TRUE | Bound reached | Timeout |
| --- | ---: | ---: | ---: |
| Plain BMC | 4 | 55 | 41 |
| With --k-induction | 50 | 10 | 40 |
| With --k-induction and invariant loads | 76 | 1 | 23 |

Of the 50 induction misses, 24 reported missing historical allocation
identities, six reported the step unavailable, three reached a step solve
without either message and 17 never logged a step solve. In ucb1400_core
(index 0), plain BMC grew from 50 symbols at depth one to 146 at three,
where it timed out solving. With induction the arbitrary header allowed
a pointer to an earlier allocation. The walker could not prove that arm
unreachable even after proposing the correct scalar invariant. At the
longer limit the base solver took 17.43 seconds at depth three versus
0.34 seconds walking, then timed out solving depth five.

A simpler proof suffices when the scalar is only ever read. Its initializer
holds at every instruction because all uses are direct simple loads, no
pointer to it escapes and the memory model cannot decode an integer to
its unexposed address. The analysis follows every direct call and return
continuation, skips only edges contradicted by known integer comparisons
and visits each block once. Any possible error call or unhandled call
effect leaves the existing proof path intact. The proof needs no assumption
about the contents or generations of allocated objects.

This discharged 15 of the 24 historical cases and 27 previously unsolved
tasks overall. One earlier success timed out during the repeated screen
(index 45, ordinary base case, passed on retry in 3.21 seconds). I repeated
ten selected historical gains (indices 0, 5, 33, 42, 47, 53, 65, 68, 71,
76) with --incremental-bmc --k-induction, no explicit depth limit and a
60-second timeout. All ten timed out before and verified in 0.71 to 1.01
seconds after. Peak RSS fell from 541–1162 thousand KiB to 52–57 thousand
KiB. These selected gains do not estimate a full-suite success rate.

Follow-up issues: #1980
