# Restricting cross-function global-cell widening thresholds to ordered comparisons (#1511)

PR #1414 (`0bd3122b5`) added per-global widening thresholds in
`src/analysis/intervals.cpp`: for each tracked scalar global, `cells[&g]`
collected every constant compared with or switched on by any load of `g`
anywhere in the module (plus `c - 1`, `c`, `c + 1`). That gained 32
`ReachSafety-ProductLines` tasks (`minepump_spec{3,5}_*`, all proved at k = 1),
but slowed several `eca-rers2012` tasks under `-m32 --incremental-bmc
--k-induction` (`unreach-call.prp`), pushing `Problem11_label31` past the 60 s
BenchExec timeout.

## Root cause

Comparing pre-#1414 (`base`) against `main` (`head`) on the slowed ECA tasks
shows identical SMT formula sizes at k = 1 (e.g. 283 KB for `Problem11_label31`,
980 KB for `Problem18_label59`), the same check counts, and the same walk times.
The only difference in the inductive step formula is two lines per affected
global cell — the pre-state assumption and post-state candidate check for a
discrete finite-state mode variable:

| Task | Cell | Pre-#1414 (`base`) | With #1414 (`head`) |
|---|---|---|---|
| `Problem11_label31` / `17` / `34` | `@a25` | `[7, -2147483648)` | `[9, 14)` |
| `Problem18_label59` / `40` | `@a18` | `[7, -2147483648)` | `[8, 13)` |
| `Problem16_label45` | `@a16`, `@a12` | `[7, -2147483648)`, `[5, -2147483648)` | `[8, 13)`, `[5, 10)` |
| `Problem12_label53` | `@a24`, `@a7` | `[7, 16)`, `[7, -2147483648)` | `[13, 16)`, `[12, 15)` |

In `eca-rers2012`, `main()` loops forever reading `input` (compared with `1..6`)
and calling `calculate_output(input)`. The affected globals (`a25`, `a18`,
`a16`, `a12`, `a24`, `a7`) are discrete FSM state variables: `calculate_output`
only assigns them constant mode values and tests them with exact equality (`==`),
never with ordered comparisons (`<`, `<=`, `>`, `>=`). Because `cells[&g]`
included equality comparisons, widening at `main`'s loop header stopped at the
callee's equality constants, turning coarse lower-bounded intervals into tight
two-sided intervals.

Per-check profiling on `Problem12_label53` (k = 1) shows the division
abstraction is SAT on `reach_error`, triggering exact bit-vector solving for
the divisions/remainders in `calculate_output`. With the tighter discrete-state
hypotheses (`@a24 in [13,16)` and `@a7 in [12,15)`), the exact-step Bitwuzla
queries take 21.5 s (first exact query, bit-blasting exact divisions) + 38.7 s
(`reach_error`) = 72.7 s total, versus 36.8 s total before #1414. Because every
guard on those mode variables in `calculate_output` is already an exact equality
test, tightening their interval does not rule out any error branch; it only
hardens the exact-division bit-vector queries.

By contrast, the 32 `minepump_spec{3,5}_*` tasks gained by #1414 rely on
`@waterLevel in [0,3)`, where `waterLevel` is bounded across callees by ordered
comparisons (`waterLevel < 2` in `waterRise` and `waterLevel > 0` in
`lowerWaterLevel`).

## The change

`Program::Program` in `src/analysis/intervals.cpp` now populates `cells[&g]`
only from ordered integer comparisons (`ICmpInst` with `!cmp->isEquality()`),
omitting equality comparisons (`==`, `!=`) and `SwitchInst` cases.
Intra-procedural `thresholds(f)` is unchanged.

Soundness is unaffected: widening thresholds only choose where an
over-approximation stops during the ascending pass, so omitting equality/switch
thresholds yields a coarser (still sound) abstract fixpoint, and k-induction
still verifies every candidate before assuming it.

## Measurements

Measured sequentially on CPU cores `0-9` (`taskset -c 0-9`, `-m32
--incremental-bmc --k-induction --property-file unreach-call.prp`):

### `eca-rers2012` (`head` vs `fix`)

| Task | Verdict | `head` wall (vereda) | `fix` wall (vereda) | Change |
|---|---|---|---|---|
| `Problem11_label31` | FALSE | 129.87 s (129.571 s) | 93.93 s (93.655 s) | -27.7% |
| `Problem18_label59` | TRUE | 110.53 s (110.195 s) | 64.19 s (63.761 s) | -41.9% |
| `Problem16_label45` | TRUE | 108.92 s (108.597 s) | 64.89 s (64.612 s) | -40.4% |
| `Problem11_label17` | TRUE | 112.43 s (112.201 s) | 79.50 s (79.275 s) | -29.3% |
| `Problem12_label53` | TRUE | 83.31 s (82.840 s) | 41.15 s (40.644 s) | -50.6% |
| `Problem18_label40` | TRUE | 74.40 s (73.995 s) | 39.56 s (39.217 s) | -46.8% |
| `Problem11_label34` | FALSE | 65.00 s (64.728 s) | 99.04 s (98.778 s) | +52.4% |
| **Sum (7 tasks)** | | **684.46 s** | **482.26 s** | **-29.5%** |

All 7 tasks produce identical interval candidates to pre-#1414 `base`.

### `product-lines` (`minepump_spec{3,5}_*`)

All 81 expected-true `minepump_spec{3,5}_*` tasks (including all 32 tasks
gained by #1414, which time out without cell thresholds) still pass as
`VERIFICATION SUCCESSFUL` at bound 1 on `fix` (81 passed, 0 failed in 17 s
total). Representative gained tasks:

| Task | `base` (5 s limit) | `head` wall (vereda) | `fix` wall (vereda) |
|---|---|---|---|
| `minepump_spec3_product49.cil` | TIMEOUT | 0.22 s (0.025 s) | 0.22 s (0.025 s) |
| `minepump_spec3_product54.cil` | TIMEOUT | 0.21 s (0.029 s) | 0.22 s (0.029 s) |
| `minepump_spec3_product62.cil` | TIMEOUT | 0.21 s (0.029 s) | 0.22 s (0.029 s) |
| `minepump_spec5_product36.cil` | TIMEOUT | 0.22 s (0.027 s) | 0.21 s (0.026 s) |
| `minepump_spec5_product52.cil` | TIMEOUT | 0.21 s (0.030 s) | 0.21 s (0.030 s) |
| `minepump_spec5_productSimulator.cil` | TIMEOUT | 0.31 s (0.067 s) | 0.32 s (0.069 s) |

Follow-up issues: none (addresses #1511).
