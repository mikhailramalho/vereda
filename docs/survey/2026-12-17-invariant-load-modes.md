# Invariant loads across BMC modes (#1373)

The proof uses the entry CFG and invariant values. It needs no base case
or inductive step. Run it after option validation for single unreach-call
in incremental BMC, plain BMC and both k-induction modes. Explicit global
and per-loop bounds still use the walker, as do unroll counts in plain BMC.
This preserves the unwinding assertions a caller can request independently
of whether an error call is reachable. Formula dumps, invariant markers and
multi-property reporting still require the walk.

I repeated the [100-task screen](2026-12-16-invariant-global-loads.md)
with incremental BMC and no induction, using the same inputs, depth four
and eight-second limit. All four earlier successes remained successful.

| Incremental BMC | TRUE | Bound reached | Timeout |
| --- | ---: | ---: | ---: |
| Before | 4 | 55 | 41 |
| With invariant loads | 57 | 22 | 21 |

The new proof handled 54 tasks, including one previous success. The other
three successes came from the walker. The induction run in the original
screen solved 76, so induction still helps when this proof cannot decide.

Follow-up issues: #1980
