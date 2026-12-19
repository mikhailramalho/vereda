# Guarded escape tracking for opaque calls (#2245)

## Problem

An opaque call (an undefined external function or an indirect call to
`__vereda_unknown_target`) allows external code to retain pointers it receives
and reach them on subsequent opaque calls. Previously, `Memory::pointers`
walked both arms of `ite(c, a, v)` array joins without propagating `c`, and
`Memory::havocCall` dropped path conditions along multi-hop edges. As a result,
an object passed to an opaque call only on an infeasible path (such as
`if (x * x == 2) ext2(d)` or a dead `__vereda_unknown_target` dispatch arm)
escaped unconditionally, allowing a later opaque call on any path to clobber
its storage and produce a wrong `VERIFICATION FAILED`.

## Changes

- **Path-guarded pointer graph (`Memory::pointers`):** Replaced the recursive
  array walk with a two-pass topological DAG traversal that propagates `c` to
  the `then` arm and `!c` to the `else` arm (pruning dead arms via `side(c)`),
  folds incoming disjunctions back-to-front so `if / else-if / else` cascades
  collapse to their parent guard, deduplicates `(object, target, cond)` edges,
  and caches `shared` nodes only when reached under `true`.
- **Symmetric reachability disjunction folding (`Terms::joinGuards`):** Extended the `Or`-chain
  collapse rules to apply when either operand is an `Op::Or` and to check both
  arms of the `Or`, so join conditions arriving in reverse order still collapse
  to `true` instead of lingering as large tautologies. Ordinary `Terms::lor`
  retains its established solver formula shape; see the
  [solver-cost analysis](2026-12-19-reachability-disjunctions.md).
- **Single-pass SCC reachability and target merging (`Memory::havocCall`):**
  Aggregated root conditions across all pointers once per call, merged all
  write targets into one `havocTargets` map so each object receives at most one
  fresh `havoc#` array per call, and condensed reachable objects into strongly
  connected components with a single Tarjan pass. Within each SCC, a node `u`
  is reached by at least one edge under
  `entry[u] || (cActive[cid] && internalIn[u])`, which is sound for arbitrary
  cycles, exact on DAGs, avoids widening cycles to `true`, and preserves
  per-node incoming guards inside multi-node SCCs.
- **Selector-free non-exact provenance edges (`Memory::havocProv`):** Recorded
  each `havocCall` provenance choice term with its targets' escape guards
  (`where`) and exact selector guards (`where && pick == tag`). Non-exact
  reachability (`havocCall`) reads `where` directly without chaining
  unconstrained fresh selectors across consecutive calls and without losing
  complex branch guards to `MaxReachCondition`; exact leak queries retain the
  selector guard.
- **Pinned `bases` row folding (`Terms::pinSelect`, `Memory::pinBase`):**
  Recorded already-asserted `(= (select bases id) base)` equalities in `Terms`
  (rolled back alongside `rollbackConstraints`) so `select(bases, id)` folds to
  `base` after path facts simplify a symbolic object ID. On the TTM driver
  benchmark this eliminates 11 of 13 spurious `__vereda_unknown_target`
  fallback arms at `k = 1` where `bdev->driver` had previously remained
  `bvsub(base#6, select(bases, 6))`.

## Design notes

- A naive per-SCC `enter[cid]` broadcast without `internalIn[u]` broke
  `tests/memory_havoc_provenance.cpp` when two conditionally reached targets
  formed a 2-node SCC: entering at `target2` leaked into `target1` even when
  `!where1`. Requiring `internalIn[u]` fixed this in linear time.
- Passing `where && pick == tag` through `havocProv` for non-exact reachability
  chained unconstrained selectors across the 25+ consecutive bodyless calls in
  `esbmc/34_llvm_01`, exhausting the 4 GB limit during walking. Dropping the
  fresh selector for `!exact` while keeping `where` restored `esbmc/34_llvm_01`
  to 0.89 s (152 MB), faster than baseline (1.03 s, 163 MB).
- Running Tarjan per candidate root inside `for (i : ps)` caused quadratic
  root-by-edge disjunctions on `ttm.ko --unwind 2` (32.9 s walk, 1134 MB).
  Aggregating `start[r]` and running Tarjan once per `havocCall` reduced the
  walk to 9.5 s and 281 MB.

## Verification

Measured on x86_64 Linux with Clang 23 and Bitwuzla:

| Benchmark / Suite | Baseline (`7e6c213b`) | Fix |
|---|---|---|
| `opaque_escape_guarded_safe.c` (`-m64`, `unreach-call`) | `VERIFICATION FAILED` (0.016 s) | `VERIFICATION SUCCESSFUL` (0.02 s) |
| `opaque_escape_guarded_false.c` (`-m64`, `unreach-call`) | `VERIFICATION FAILED` | `VERIFICATION FAILED` |
| `opaque_escape_indirect_safe.c` (`-m32`, `-m64`) | `VERIFICATION FAILED` | `VERIFICATION SUCCESSFUL` |
| `opaque_escape_indirect_false.c` (`-m32`, `-m64`) | `VERIFICATION FAILED` | `VERIFICATION FAILED` |
| `ttm.ko` (`-m64`, `unreach-call.prp`, `--unwind 1 --no-unwinding-assertions`) | `VERIFICATION FAILED` (10.73 s, 349 MB) | `VERIFICATION SUCCESSFUL` (1.03 s, 179 MB) |
| `esbmc/34_llvm_01` | `VERIFICATION FAILED` (1.03 s, 163 MB) | `VERIFICATION FAILED` (0.89 s, 152 MB) |
| Unit tests (105 tests incl. `memory_havoc_provenance`, `sc_native`) | — | 105 / 105 passed |
| Related `vereda` suite (`havoc\|opaque\|escape\|leak\|memtrack\|free_after\|indirect\|extern\|provenance\|pointer_context\|bases\|mem_`) | — | 989 / 989 passed |

Under `--incremental-bmc --k-induction`, `ttm.ko` no longer reports a wrong
`FALSE_REACH` at `k = 1`; the inductive step is currently unavailable because
of loop allocations (`ttm_bo_cleanup_refs_or_queue: sync_obj`).

## Review corrections

The provenance traversal now includes copy edges in its topological graph,
retains overwritten-index information per traversal state, and preserves
absolute-address targets in opaque provenance metadata. The memcpy regressions
exercise 16 and 20 iterations with a failing 30-second limit. Details and
additional measurements are in [the traversal analysis](2026-12-19-guarded-escape-dag.md).

The suffix-summary replay expectations remain unchanged. A controlled
comparison isolated their regression to symmetric disjunction folding
activating an existing loop shortcut despite fresh symbolic inputs. The walker
now keeps those iterations on the normal bound schedule; see
[the suffix-summary analysis](2026-12-19-suffix-summary-guard-folding.md).

Follow-up issues: #1440
