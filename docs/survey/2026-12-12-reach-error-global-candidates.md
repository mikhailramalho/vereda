# Error calls and scalar global interval candidates

A defined `reach_error` in a loop does not by itself suppress global interval candidates. In a 32-bit probe the loop lives in a helper so the frontend keeps `g` in memory. Starting from zero, the loop increments `g` only when it is nonzero and then checks that it is zero. With incremental BMC and k-induction, the supplied main binary printed `Loop invariant candidate @g in [0,1)` and proved the loop at bound 1 with a verifier assertion, a direct abort, and a labelled call to a wrapper around abort, `__VERIFIER_error`, or a noreturn `__assert_fail`.

A more discriminating probe exposes the loss. The safe regression cycles a global between 0 and 1 and checks its value at iteration 80. The error branch can also be taken if unsigned `i / 3 == 7 && i > 23`. No integer satisfies both comparisons, but interval analysis can reach that arm. Its `__assert_fail` declaration omits noreturn. At both pointer widths the original worktree proposed only the loop counter interval and reached bound 4 without a verdict. The fix adds `Loop invariant candidate @state in [0,2)` and proves the property at bound 1. A separate probe with an unannotated `__VERIFIER_error` in the wrapper also lost the global interval before the fix.

The gate is in interprocedural interval transfer. A defined callee supplies its joined return state. A potentially writing external call can reset all tracked global ranges. If a failure builtin appears to return in LLVM IR, this reset can flow through the wrapper's return and around the loop backedge. An annotated libc failure that ends in LLVM `unreachable` already has no returning summary. The global recurrence producer counts stores in direct callees and has no blanket call-write veto.

Interval transfer now stops at the checked `reach_error` call under unreach-call, matching the walker even when the function has a body. It also recognizes ordinary calls to noreturn declarations, the modeled process exits, and bodyless assertion failures that end single-property execution. Ordinary defined helpers still contribute their reachable return states. In the negative regression a helper has an error arm and a returning arm that writes 3. Both widths report the reachable violation. The transition write set and the inductive checks on every proposed invariant keep their existing semantics.

## Benchmark

The sample uses SV-Benchmarks revision `7512b3bc770`. In order, the four strata were `loop-*`, `nla-digbench`, `product-lines`, and `eca-rers2012`. For each stratum we sorted its task YAML paths, kept expected-true unreach-call tasks whose input defines a `reach_error` that directly calls `__assert_fail`, and drew ten with Python's `random.Random(20261212).sample` using one generator across strata. All 40 selected tasks specify ILP32. Each run used the YAML property and data model, LLVM 23, incremental BMC and k-induction, with two verifier slots and a 60-second wall limit including compilation. The before column is main at `bd20445e` and the after column this change on main at `3ee99cf5`, so the columns also differ by the main changes between them.

| Family | Proved before / after | 60 s limit before / after | Summed seconds before / after |
| --- | ---: | ---: | ---: |
| `loop-*` | 6 / 6 | 4 / 4 | 243.54 / 242.90 |
| `nla-digbench` | 0 / 0 | 10 / 10 | 600.07 / 600.08 |
| `product-lines` | 10 / 10 | 0 / 0 | 3.09 / 1.90 |
| `eca-rers2012` | 7 / 7 | 3 / 3 | 210.64 / 217.49 |

Both runs proved the same 23 tasks. The other 17 exhausted the limit on both binaries. No verdict changed in this draw. The reduced regression demonstrates the precision gain independently of the benchmark.

Follow-up issues: none; no sampled task depends on the case fixed here.
