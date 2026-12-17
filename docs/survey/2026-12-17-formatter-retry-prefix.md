# Reusing a finite base prefix between induction retries

The delayed error control in #2080 exposed a cost of reaching more
inductive steps. Previously the arbitrary header stopped at a historical
pointer. Once formatting could proceed, retries at depth one advanced the
reachable base through bound four. Depth two remained inconclusive.
Depths three and four then solved increasingly expensive arbitrary states
before the base could expose the error at the next bound.

A base advanced between retries has already discharged its safety checks
when it returns an open bound. Whether the solver or folding discharged
them makes no difference when reusing that prefix. Apply the existing
finite cut priority there after a settled inconclusive step. This still
requires a finite certificate for every open cut. Fresh base bounds,
untried configurations and the final induction opportunity keep their
existing order. Deferral gives no evidence for a verdict.

Two paired benchmark runs gave the following wall times. Both controls
still reported FALSE on both word sizes.

| Delayed error | cef239961 vs revised | 0703adba3 vs revised |
| --- | --- | --- |
| 32-bit | 1.13 s → 1.22 s | 3.18 s → 1.24 s |
| 64-bit | 1.82 s → 1.94 s | 6.52 s → 1.91 s |

Peak memory in the 64-bit comparison with 0703adba3 fell from 175 to
120 MB. The alias control took 1.12 s before and after on 32-bit and
1.43 s before and 1.45 s after on 64-bit.

Follow-up issues: none
