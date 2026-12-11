# Inductive step: scoped candidate equalities and fact learning (#1478)

Canonicalizing singleton unit-coefficient modular equalities (`x == c`, `x == y`)
in `holds()` and calling `enc.learn(h, a.facts)` on assumed step candidates after
all preservation checks at a header are emitted yields five new 30-second proofs
on the 575-task NLA `no-overflow` suite with zero wrong verdicts, while avoiding
the affine-cone expansion regressions documented in
`2026-12-11-step-affine-substitution.md`.

## Design and soundness

1. **Canonical non-expanding equalities in `holds()`** (`src/walker/walker.cpp`):
   When an unconditional candidate has no explicit remainder (`!c.modulus`) and
   a single-element allowed range (`c.allowed.size() == 1 &&
   c.allowed[0].isSingleElement()`), constant terms are folded into the RHS
   modulo `2^w` and duplicate terms are combined.
   - If one term remains with unit coefficient (`+1` or `-1` mod `2^w`),
     `holds()` emits `t.eq(x, const)`.
   - If two terms remain with zero constant offset and opposite unit
     coefficients (`x - y == 0`), `holds()` emits `t.eq(x, y)`.
   - Multi-term affine equalities (such as `6*n - z == -6` or five-term
     difference invariants) retain `bvult(sub(sum, rhs), 1)` so neither
     `Encoder::facts` nor Bitwuzla's equality substitution expands a leaf into a
     multi-term affine cone.
   All rewrites are exact identities in `Z / 2^w Z`; no division, sign
   extension, or overflow assumption is inferred.

2. **Scoped fact learning in `candidates()`** (`src/walker/walker.cpp`):
   Only when `assume` is true, and only *after* both `collect(opts.candidates->list, ...)`
   and `collect(opts.candidates->innerBounds, ...)` have recorded every
   preservation check at the header, each arrival runs `enc.learn(h, a.facts)`
   alongside `a.guard = t.land(a.guard, h)`.
   - A candidate's preservation check at `i == 1` (and at inner-loop back edges)
     never sees its own postcondition in `a.guard` or `a.facts`.
   - `a.facts` is a persistent per-arrival trie intersected at joins via
     `common(arrivals)`; facts never leak into the global term cache.
   - `Encoder::learn` connects only distinct roots (`rx = root(into, x)`,
     `ry = root(into, y)`, `rx != ry`) with `ry` a constant or leaf, so cycles
     are structurally impossible and expressions never expand.
   - All signed/unsigned overflow predicates remain exact checks on the
     instruction operands; `Terms::assuming` / `Terms::srange` folds an overflow
     check to `false` only when the learned bounds mathematically guarantee no
     wrap-around.

## Measurements on NLA `no-overflow` (575 tasks)

Measured on branch `perf/1478-affine-subst` vs baseline `origin/main`
(`74abca0ce`), LLVM 23 clang, `--property-file no-overflow.prp
--incremental-bmc --k-induction`, YAML data model (`-m32`), pinned to CPUs
10–19 (`taskset -c 10-19`), 30-second external timeout per task, 10 workers.

| Suite | Before (T / F / TO / W, wall sum) | After (T / F / TO / W, wall sum) |
|---|---:|---:|
| `nla-digbench` (55) | 12 / 20 / 23 / 0 (736.2 s) | 12 / 20 / 23 / 0 (740.2 s) |
| `nla-digbench-scaling` (465) | 338 / 17 / 110 / 0 (4151.2 s) | 337 / 17 / 111 / 0 (4248.6 s) |
| `recursified_nla-digbench` (55) | 11 / 19 / 25 / 0 (800.3 s) | 11 / 19 / 25 / 0 (820.9 s) |
| **Total (575)** | **361 / 56 / 158 / 0 (5687.7 s)** | **360 / 56 / 159 / 0 (5809.6 s)** |

Zero wrong verdicts (`0W`) across all 575 tasks.

### Gains (5 tasks: TIMEOUT → TRUE)

| Task | Before | After |
|---|---:|---:|
| `nla-digbench-scaling/cohencu-ll_valuebound10.yml` | TIMEOUT (30 s) | TRUE 0.542 s |
| `nla-digbench-scaling/cohencu-ll_valuebound20.yml` | TIMEOUT (30 s) | TRUE 0.570 s |
| `nla-digbench-scaling/cohencu-ll_valuebound50.yml` | TIMEOUT (30 s) | TRUE 0.531 s |
| `nla-digbench-scaling/cohencu-ll_valuebound100.yml` | TIMEOUT (30 s) | TRUE 0.533 s |
| `nla-digbench-scaling/ps3-ll_valuebound20.yml` | TIMEOUT (30 s) | TRUE 13.131 s |

Among tasks solved by both binaries, `cohencu-ll_valuebound{1,2,5}` also dropped
from 5.26 s, 16.65 s, and 18.48 s to 0.55 s, 0.54 s, and 0.52 s (all proved at
`k = 1`).

### Losses and paired sequential verification

Six tasks timed out in the 10-worker batch; sequential paired re-runs on CPUs
10–19 (30 s timeout) isolate two genuine regressions and four load-sensitive
cutoff cases:

| Task | Batch before / after | Sequential before / after | Cause |
|---|---:|---:|---|
| `cohencu-ll_unwindbound1.yml` | 13.85 s / TO | 8.43 s / TO (64.0 s) | Discharging spurious `step.product` checks at `k = 1` moves solver to a harder check before falling back to base `k = 3` |
| `cohencu-ll_unwindbound2.yml` | 10.53 s / TO | 7.53 s / TO | Same as `cohencu-ll_unwindbound1` |
| `ps5-ll_valuebound10.yml` | 18.91 s / TO | 11.33 s / 16.84 s | Passes in both; minor solver search shift from `y == c` aliasing |
| `egcd3-ll_valuebound10.yml` | 27.39 s / TO | 17.84 s / 17.64 s | Batch load noise |
| `fermat1-ll_valuebound10.yml` | 24.52 s / TO | 16.43 s / 16.74 s | Batch load noise |
| `sqrt1-ll_unwindbound50.yml` | 29.99 s / TO | 21.24 s / 21.34 s | Batch load noise |

`vereda/difference_false` (which regressed to >110 s when multi-term equalities
were isolated into `t.eq`) passes in 2.76 s (32-bit and 64-bit).

### Root cause of `cohencu-ll_unwindbound{1,2}`

Per-check solver tracing on `cohencu-ll_unwindbound1` at `k = 1` shows:

- `[CHECK #0]` (line 33, `n in [0, 32769)`): UNSAT in 0.020 s
- `[CHECK #1]` (line 33, `6*n - z == -6`): UNSAT in 0.003 s
- `[CHECK #2..#11]`: all folded to `false` by the learned range `n in [0, 32769)`
- `[CHECK #12]` (line 51, `arithmetic overflow on sub` in `2*y*y - 3*x*z - 18*x - 10*y + 3*z - 10`): **UNSAT in 30.805 s**
- `[CHECK #13]` (line 51, `arithmetic overflow on add`): **SAT in 0.125 s**

On `cohencu-ll_valuebound*`, `a <= 100` bounds `n <= 100` and `y <= 30301`, so
`2*y*y` cannot overflow `INT64_MAX` and all line-51 checks fold away at `k = 1`.
On `cohencu-ll_unwindbound{1,2}`, `a` is an unconstrained `short` (up to
32767), so `n = 32768` gives `y = 3,221,323,777` and `2*y*y ≈ 2.075e19 >
INT64_MAX`; the line-51 checks therefore survive. On `main`, `n` had no range in
`a.facts`, so an earlier spurious `step.product.194` check in `#2..#11` returned
SAT in 3.66 s before `#12` was ever reached. Discharging those spurious checks
exposes the individual-check ordering bottleneck (#1415: proving a 30.8 s UNSAT
check immediately before a 0.125 s SAT check). Restricting `enc.learn` to
equalities only would restore `unwindbound{1,2}` to `main` but forfeit all four
`cohencu-ll_valuebound{10,20,50,100}` proofs.

## Validation

- Added regression tests `tests/vereda/step_affine_cohencu_safe.c`,
  `tests/vereda/step_affine_overflow_false.c`, and
  `tests/vereda/step_affine_preservation_false.c`.
- Full `vereda` test suite (`ctest -L vereda -j8`) passes (4,787 passed, 10
  skipped, 0 failed).

Follow-up issues: #1415 (step check ordering / aggregate query for the
`cohencu-ll_unwindbound{1,2}` `#12` vs `#13` bottleneck).
