# Scoped base yield before exact division induction

## Problem

After #2273 added packed multi-tuple state-closure candidates, seven
`eca-rers2012/Problem11` tasks labelled false (`label08`, `29`, `36`, `43`,
`49`, `51`, `58`) timed out at 60 s and 120 s on sequential k-induction, even
though BMC finds each bug at bound 3 in under 1 s. Two factors combined at
`k = 1`: checking the 64-bit packed tuple candidate before `reach_error` took
over 60 s, and once `reach_error` was checked first its division abstraction
returned SAT and triggered a slow exact division re-solve before BMC could
advance to bound 3.

An earlier unrestricted version (`274769882`) yielded to BMC before every exact
step (including floating-point) and enabled `propertyFirst` on every program's
first step round. That recovered all seven `Problem11` tasks, but slowed down:
- floating-point benchmarks and synthetic nonlinear FP probes by 2x–64x
  (`filter1.c.v+lhb-reducer` 4.9 -> 8.5 s, `interpolation2.c.p+cfa-reducer`
  2.6 -> 5.9 s, `basecost_div_4` 1.5 -> 95.8 s), because BMC unrolls exact
  IEEE-754 arithmetic across 3 iterations while the exact `k = 1` step proves
  UNSAT directly; and
- `nla-digbench-scaling/cohencu-ll_valuebound100` (32.2 -> 54.2 s), because
  enabling `propertyFirst` unconditionally altered candidate-drop order on
  ordinary numeric loops without packed closure candidates.

## Design

In `src/driver/main.cpp`, scope both mechanisms structurally without time
limits or tuned constants:

1. **Division-only `BaseYield::Exact`:** Give the reachable base case its next
   configured bound once (`!baseHasAdvanced`) before exact solving only when
   `state.terms.hasAbstractDivisions() && !state.terms.hasAbstractFloatingPoint()`.
   Steps with abstract floating-point go directly to exact `k = 1` solving.
2. **Packed-candidate startup `propertyFirst`:** Enable `propertyFirst` on the
   abstract step before the base has advanced only when the step carries a
   packed multi-tuple closure candidate (`c.zeroExtendTerms && c.allowed.size() > 1`),
   preserving the existing multi-header condition
   (`additionalHypotheses && stepHeaders.size() > 1`).

An ablation removing `propertyFirst` confirmed it is necessary for all seven
`Problem11` tasks (all seven timed out at 60 s without it). Lazy model-guided
division refinement without `BaseYield::Exact` also timed out at 60 s on all
seven because 94–100 unconstrained `SRem` operations across untaken branches
were violated in the abstract SAT model.

## Measurements

Measured with Clang 23, Bitwuzla, `--incremental-bmc --k-induction`,
`unreach-call.prp`, each task's data model, 60 s wall limit, and 8 GiB
address-space cap:

| Task | `main` (`513e994cb`) | Unrestricted (`274769882`) | Scoped fix |
|---|---:|---:|---:|
| `Problem11_label08` | TIMEOUT (120 s) | FALSE (27.8 s) | FALSE (25.7 s) |
| `Problem11_label29` | TIMEOUT (120 s) | FALSE (21.5 s) | FALSE (18.9 s) |
| `Problem11_label36` | TIMEOUT (120 s) | FALSE (25.1 s) | FALSE (22.8 s) |
| `Problem11_label43` | TIMEOUT (120 s) | FALSE (26.8 s) | FALSE (24.6 s) |
| `Problem11_label49` | TIMEOUT (120 s) | FALSE (22.5 s) | FALSE (25.5 s) |
| `Problem11_label51` | TIMEOUT (120 s) | FALSE (17.6 s) | FALSE (20.8 s) |
| `Problem11_label58` | TIMEOUT (120 s) | FALSE (24.6 s) | FALSE (20.5 s) |
| `Problem10_label24` | TIMEOUT (60 s) | FALSE (55.7 s) | FALSE (51.1 s) |
| `cohencu-ll_valuebound100` | TRUE (32.2 s) | TRUE (54.2 s) | TRUE (36.7 s) |
| `filter1.c.v+lhb-reducer` | TRUE (4.9 s) | TRUE (8.5 s) | TRUE (4.55 s) |
| `filter1.c.v+nlh-reducer` | TRUE (3.0 s) | TRUE (6.6 s) | TRUE (2.98 s) |
| `interpolation2.c.p+cfa-reducer` | TRUE (2.6 s) | TRUE (5.9 s) | TRUE (2.87 s) |
| `sqrt1-ll_unwindbound2` | TRUE (1.4 s) | TRUE (0.3 s) | TRUE (0.30 s) |
| `basecost_div_4` (synthetic FP) | TRUE (1.5 s) | TRUE (95.8 s) | TRUE (1.82 s) |

On a 28-task stratified seeded sample (`seed=20261220`, 60 s cap) from nightly
tasks where `"solving exact step"` fired across `ReachSafety-ECA`,
`Combinations`, `Floats`, and `Loops`, `BaseYield::Exact` gained 2/5 sampled
`ReachSafety-ECA` timeouts (`Problem10_label12`, `Problem10_label24`) and 0 in
`Floats` or `Combinations`. All 10 synthetic FP probes return to baseline times
with the scoped fix, and existing `kinduction` regressions pass unchanged.

Follow-up issues: none
