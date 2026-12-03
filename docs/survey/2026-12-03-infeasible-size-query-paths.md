# Stop paths proved infeasible by memory-size queries

Recorded 2026-12-03. Related issue: #791.

`Walk::single` asks the solver whether a symbolic memory length has one value
on the current path. Its first query establishes feasibility. Previously an
UNSAT result cached the guard's identity and returned zero, allowing the caller
to continue as if it had encountered a reachable zero-length operation.
Descendant guards had different identities, and an explicit unwind bound
disabled the ordinary loop-header feasibility queries.

`single` now clears the active guard when it discovers or recalls infeasibility.
Its callers stop before updating memory. The memory-intrinsic dispatcher passes
the updated guard back to the call walker; nondeterministic-memory and scanf
handling also return the cleared guard. A genuinely zero length leaves the
guard intact. The size helper retains its optional result for non-singleton
lengths and does not assert a global assumption or remove earlier checks.

## Measurements

Both builds start from main `9b830d2c`, with LLVM 23.1.6, camada 0.27,
Bitwuzla 0.11.1 and RelWithDebInfo. The input is the unchanged
SV-Benchmarks `uthash_SFH_test9-2.i` recorded in the #758 investigation.
Runs use LP64, default checks, `--unwind 63 --dump-smt-only --dump-dir`,
on separate permitted cores (20 for main, 21 for the change), concurrently.
This is one paired measurement, not a broad benchmark or a completed
verification of the full 1,000-insertion task. Suite runs briefly overlap
the pair; the large improvement is not a claim about small timing differences.

| Metric | Main | Change |
| --- | ---: | ---: |
| Walk time, including solver queries | 461.091 s | 150.097 s |
| Walk peak memory | 7,928 MB | 2,624 MB |
| Checks | 141 | 57 |
| Symbols | 69 | 69 |
| SMT dump size, rounded | 480 MiB | 3.1 MiB |

The change still pays for the first infeasibility query. Once that query
returns UNSAT, the rehash loops no longer unroll under the rejected guard.
The 67% walk-time reduction comes from avoiding that subsequent work.

The solver-state-sensitive `esbmc/32_floppy` comparison through `tests/bench.py`
reports no regression: walk 33.43 to 33.80 s, solve 37.04 to 36.85 s, wall
73.07 to 73.30 s, peak memory 1,496 to 1,489 MB, FAILED in both builds.
This is a single paired sample on CPUs 22-39,62-79; these small differences
are neutral, not established performance changes.

## Validation

The new C regressions use the impossible predicate `x*x == 3` modulo 256 with
a symbolic memory length. On main they still unroll the following volatile
loop; with the change they do not. They cover memset, memcpy, memmove,
`__VERIFIER_nondet_memory` and scanf's unbounded string conversion. The scanf
configuration forces allocation success so the query is reached on its only
continuing path. Additional runs preserve earlier and sibling assertion
failures under multi-property mode and a failure after a reachable zero-length
operation.

The Vereda suite has 1,477 passes and one existing skip
(`path_facts_late_branch`), with no failures. The imported sample
(`ctest -LE vereda -I 1,8000,7`) has 443 passes and 491 skips, with no failures.
Tests use 40 workers on CPUs 20-39,60-79.

## Scope

This stops work after a query has proved the path impossible. It does not
eliminate the initial expensive query caused by loss of old guard literals.
That independent precision problem, including the diagnostic guard-scan
experiment, is tracked separately.

Follow-up issues: #790.
