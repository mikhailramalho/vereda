# Sharing a ModuleSlotTracker when describing loop invariant candidates (#1569)

`Candidate::describe()` previously formatted each operand via
`Value::printAsOperand(os, false)`, which constructs a fresh
`llvm::ModuleSlotTracker` and rescans the enclosing function whenever an operand
is unnamed. Both `reachableCandidates()` (during candidate deduplication) and
`src/driver/main.cpp` (when logging initial, retired, dropped, and extra
candidates) called `describe()` in a loop over all candidates, turning candidate
description into quadratic work in the number of header phis.

## Change

`Candidate::describe(llvm::ModuleSlotTracker &mst) const` now incorporates
`header->getParent()` into the caller-supplied slot tracker (a no-op when the
same function is already incorporated) and prints each operand with
`printAsOperand(os, false, mst)`. The zero-argument `Candidate::describe()`
delegates to it with a local `ModuleSlotTracker(m, /*ShouldInitializeAllMetadata=*/false)`.

`reachableCandidates()` creates one `ModuleSlotTracker` for the entry module and
shares it across candidate normalization and deduplication. `src/driver/main.cpp`
creates one `ModuleSlotTracker` for the loaded module (which is immutable after
IR preparation) and shares it across initial candidate logging, retired-loop
candidate logging, `inductiveStep()` drop logging, and additional-recurrence
logging. Because `ModuleSlotTracker` allocates its slot table lazily, runs
without loop invariant candidates pay no setup cost.

## Measurement

Measured on unnamed-value LLVM IR loops with 400, 800, and 1,600 header phis
(emitting 400, 800, and 1,600 candidates in `reachableCandidates()`, 1,604 with
additional recurrences), pinned to cores 10-19. Candidate log lines before and
after are byte-for-byte identical.

### Direct `describe` scaling (400 / 800 / 1,600 candidates)

| Header phis | Candidates | Unshared `printAsOperand` | Shared `ModuleSlotTracker` | Speedup |
| ---: | ---: | ---: | ---: | ---: |
| 400 | 400 | 38.99 ms | 0.29 ms | 134x |
| 800 | 800 | 171.80 ms | 0.60 ms | 286x |
| 1,600 | 1,600 | 734.34 ms | 1.19 ms | 617x |

Unshared `describe` scales quadratically (~4.3x per doubling of phis); shared
`ModuleSlotTracker` scales linearly (~2.0x per doubling).

### End-to-end `vereda --k-induction --max-k-step 1 --dump-smt-only`

| Header phis | Candidates logged | Before (`1a953ee2`) | After | Saved |
| ---: | ---: | ---: | ---: | ---: |
| 400 | 404 | 0.240 s | 0.231 s | 0.009 s |
| 800 | 804 | 0.881 s | 0.667 s | 0.214 s |
| 1,600 | 1,604 | 3.430 s | 1.934 s | 1.496 s |

## Validation

Added `tests/candidate_describe.cpp` (`vereda/candidate_describe`), verifying
byte-for-byte equivalence between `c.describe(mst)` and `c.describe()` across
named and unnamed local values, constants, named and unnamed globals, guards,
moduli, multi-range sets, and interleaved multi-function candidates, plus linear
scaling on 1,600 unnamed header-phi candidates.

Full `vereda` test suite (`ctest --test-dir build -L vereda -j8 --output-on-failure`):
`100% tests passed, 0 tests failed out of 4852` (4,842 passed, 10 skipped, 462.87 s real).

Follow-up issues: none filed.
