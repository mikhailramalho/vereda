# Exact lifetime bounds for fresh objects (#1222)

Baseline: main at 4efb5fc4. Times below are guides from a loaded machine,
not thresholds.

## Representation and correctness

Keep the lifetime array and add `State::deadThrough`, an upper bound on the
candidate object IDs of every lifetime store in that state. It starts at zero.
`setLive` raises it using `Memory::candidates`; `free` delegates to `setLive`.
Snapshots copy the bound, pairwise joins take the maximum, and grouped joins
require matching bounds as well as matching lifetime arrays. Both pairwise
join paths (shared and differing byte caches) preserve the bound.

The invariant is that a valid object above the bound has a false lifetime-array
entry. Initially all entries are false. A store can change only its pointer's
candidate IDs; raising the bound to include those IDs preserves the invariant.
An array ITE can only inherit a changed entry from either input, so maximum
preserves it at joins. Object IDs grow with allocation. In particular, a fresh
allocation exceeds every object an earlier free may have hit. The bound counts
only object ids: a pointer loaded at a symbolic offset also lists the integer
provenance marker (-1) among its candidates, which no object has and which
`freed` and `expired` skip, so it does not raise the bound; it did in the first
version of this change, turning the fold off after any free of a loaded
pointer, such as a list node. This uses the existing
candidate/provenance invariant, including its conservative exposed-object fallback
for unexplained reads and budget exhaustion; it introduces no new alias heuristic.

`freed` and `expired` exclude untouched IDs from their candidate predicate and
avoid constructing an array read when that predicate is false. Other possible
aliases retain the original symbolic array read. Thus a pointer choosing between
a fresh object and an older freed object still observes the older object's free;
a later symbolic free that includes the fresh object raises the bound and remains
visible. Conditional frees keep the original guard through array ITEs. Stack
lifetime end/restart, constant-ID reads for leaks, and allocator address reuse use
the same bound. A false lifetime store may conservatively raise the bound too.

This deliberately keeps the existing array for older objects. It removes fresh-ID
solver work without replacing byte-state joins or the entire lifetime model.
Eager heap byte-cache join costs remain the separate #1221 investigation.

## Probe and formula inspection

The reconstructed probe is:

```c
#include <stdlib.h>
int main(void) {
  for (int i = 0; i < N; ++i) {
    int *p = malloc(sizeof(int));
    if (!p) return 0;
    *p = 1;
    if (*p != 1) abort();
    free(p);
  }
  return 0;
}
```

Run through `vereda.py` with LLVM 23's clang and
`-DN=N --no-incremental-bmc --unwind N+1`, main's binary built before editing.

At N=400 the baseline dump has 401 `select` and 399 `store` expressions.
For example, `@def1` is the guarded store at nullable object ID 1; `@def5` is
`ite malloc_succeeds#1 2 0`; `@def6` reads `(select @def1 @def5)` guarded by the
second allocation's success. Later reads chain through the preceding stores and
joins. The changed dump has zero selects and stores. Lifetime checks disappear;
the remaining assertion is the probe's unreachable/abort check.

| N | Main walk / solve (s) | Changed walk / solve (s) |
|---:|---:|---:|
| 100 | 0.090 / 1.229 | 0.188 / 0.385 |
| 200 | 0.272 / 3.979 | 0.800 / 0.759 |
| 400 | 1.037 / 21.966 | 2.667 / 0.619 |
| 800 | 15.710 / 265.648 | 11.536 / 2.790 |

All eight completed runs return SUCCESSFUL. The first N=800 baseline attempt
hit a 240 s timeout; the table uses its completed retry with a 1,800 s cap.
Sweeps and builds overlapped some measurements, so walk-time comparisons are
particularly noisy. The changed N=800 solve retains ordinary assertion work;
the lifetime-array expressions are absent. No malloc-success assumption, larger
term-folding budget, or time-based strategy was introduced.

## Validation

`memory_fresh_lifetime.cpp` fails on the baseline library at its fresh nullable
pointer folding assertion. On the changed library it checks both pointer widths,
300 earlier frees, nullable fresh IDs, symbolic two-object aliases, guarded frees,
both byte-cache join paths, multiway joins, snapshot isolation, double-free
visibility and stack lifetime restart. It uses solver UNSAT checks for symbolic
equivalences rather than comparing term shapes.

The two C regressions run 300 malloc/free iterations: the correct program must
be SUCCESSFUL, and the final repeated free must be FAILED. Both run in ILP32 and
LP64. Native clang `-O0 -g -fsanitize=address,undefined` runs give exit 0 for the
correct program and exit 1 with ASan's attempting-double-free diagnostic for the
incorrect program. The N=800 probe also exits 0 natively. LeakSanitizer is disabled
because this environment rejects its ptrace access; ASan and UBSan stay enabled.

Removing safe lifetime checks changes the ordinals of later retained checks.
Three existing negative regressions (`free_realloc_fail`, `lib_path_alloc_false`,
`lib_tempnam_wmemstream_false`) now match the error type and source line rather
than a brittle ordinal. Their required double-free/realloc violations remain
FAILED. All three pass with both binaries using the updated expectations, and
native ASan+UBSan runs also detect double frees (the deliberate SIZE_MAX native
realloc request uses `allocator_may_return_null=1`).

Both binaries ran all 1,682 memsafety tasks (`valid-memsafety.prp`) and all
1,198 Loops and Arrays tasks (`unreach-call.prp`) with each YAML data model,
`--incremental-bmc --k-induction`, 30 s per whole front-end invocation, and at
most 20 tasks at a time. The first pass had seven previously answered tasks
time out and seven previously timed-out reachability tasks answer correctly;
12 existing incorrect Juliet successes also became timeouts. All 26 differing
tasks were paired again at the same 30 s cap with four workers after the suite;
every pair matched. No answer was lost, no new YAML mismatch appeared, and no
completed FALSE diagnosis changed in the final comparison.

The final matched counts are 42 SUCCESSFUL / 1,296 FAILED / 288 TIMEOUT /
53 UNKNOWN / 3 input errors for memsafety, and 450 SUCCESSFUL / 239 FAILED /
509 TIMEOUT for Loops and Arrays. The 42 memsafety successes already disagree
with Juliet YAML expectations on main; 46 main FALSE_MEMTRACK diagnoses also
differ from YAML's valid-deref subproperty, and remain unchanged. The three input
errors are old `__builtin_va_copy` redeclarations rejected by clang. These are
existing problems of other kinds, not a benchmark-wide correctness claim.

Final requested suite halves, each with a 295 s outer timeout and `-j16`:

```text
-I 1,,2: 100% tests passed, 0 tests failed out of 2083 (77.28 s; 2 skipped)
-I 2,,2: 100% tests passed, 0 tests failed out of 2083 (71.77 s; 3 skipped)
```

Overall: 4,161 passed, five skipped, zero failed. The initial halves had two and
one failures respectively, all three being the ordinal-dependent expectations
fixed above; the error types, source lines and FAILED verdicts were retained.
Native leak detection could not be checked under ptrace restrictions. Budget
exhaustion, UNKNOWN results and clang input errors remain verification limits.

The bound relies on Memory::candidates() listing every object a freed
pointer may point to, as freed() already did for the pointer it reads.

Follow-up issues: none new. Joins of byte caches are #1221; the Juliet
wrong TRUE answers are #1504 and #1505; FALSE_MEMTRACK where valid-deref is
expected is #856.
