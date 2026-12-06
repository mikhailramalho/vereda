# Preserve ranges across PHI arrivals

The walker previously retained common facts only for the same term name on
every incoming path. A PHI joining different values, each bounded on its own
edge, could therefore lose their common interval. In ppp this made the walker
expand the parser below k=128 even though initialization of the minimum-size
128-byte input had not completed.

`Walk::learnPhiRange` takes each incoming value's range under its arrival's
facts, forms the unsigned interval hull, and learns it for the PHI result.
Each arrival's facts are a persistent edge snapshot. The result equals an
incoming value under its selected guard, so the hull holds wherever the block
is reached. The fact feeds simplification; it is not a global SMT constraint.
Unknown ranges, constants, single arrivals, and full unsigned intervals add
nothing. The existing range API's supported widths are unchanged.

At ppp k=11 the measured walk changed from 39.919 s to 0.001 s, and SMT size
from 16,796,496 to 11,459 bytes. Both runs returned UNKNOWN. Two SystemC walk
comparisons on each of token_ring.13 and pipeline, both cil variants and both
properties, produced identical dumps and timing differences in both
directions. A 500-iteration scalar loop had identical dumps but 35–50 ms extra
walk cost.

There is a known krb5Fixed tradeoff. The input-size return PHI's lower bound
folds the first initialization-loop test and removes an impossible
zero-iteration exit. Function ablation reproduces the entire formula change
using only getNumberInRange's hulls. At k=23 two base/candidate solve pairs were
7.841/9.011 s and 7.802/9.215 s. Suppressing that legitimate fold for a selected
benchmark would not be a general fix. No solver-query scheduling was changed.

Six tests cover positive and negative cases, an unknown arrival, signed
crossing-zero intervals, 64-bit unsigned wraparound, and incremental replay.
Their 16 configurations have identical base/candidate verdicts. The full
suite completed 2,269 cases: 2,264 passed, four expected skips, and one existing
libm helper thread-pool startup failure. Its isolated retry with
`PYTHON_CPU_COUNT=2` and CTest `-j1` passed: 961 calls of 121 functions, zero
failures. Combined, 2,265 cases passed and four were skipped. Future full
`-j2` runs under the two-verifier limit should set `PYTHON_CPU_COUNT=1`.

Measurements were taken on the main machine, not the box, against baseline
8aadd2f8.
