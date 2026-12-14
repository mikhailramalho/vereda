# Removing shape-specific provers, summaries and searches

Recorded 2026-12-14.

Since 2026-12-13 Vereda keeps only general mechanisms. Shape code is code that
recognises one program pattern in order to prove or summarise it. This entry
records what went, what stayed and why, and what the regression suites lost.
Removing a prover can only turn an answer into UNKNOWN (or, under a fixed
`--unwind`, into a failed unwinding assertion where a summary used to replace
the loop); no test gave a wrong verdict for its property. A BenchExec run
against the last nightly measures the effect on SV-COMP tasks.

## What was removed

Line counts are for `src/` (deleted, with lines added in brackets).

| Area | Removed | Lines |
| --- | --- | --- |
| Termination provers | `boundInclusive` (guarded `<=` rewrite), `walksObject` and `walksNarrowObject` (object-walk bound), `promoteProofCells` and the nested-loop ranking route it gated (IndVarSimplify, SimplifyCFG, InstCombine on a promoted copy), `promoteLoopCells` (peeled loop cells), `removeDescendingRecursion` with `combinedLowerBound`, and the `recursiveDescent` result | 758 (32) |
| Induction heap shortcut | `auditHeap`, `heapHeader` and their uses in the walker, `Memory::havocHeapLifetime` and `inductionHeapFits`, and the printf `%n` narrowed havoc in the header write set | 327 (6) |
| Loop-summary shapes | count-only nests, nested, quadratic and coupled accumulator recurrences in `analysis/loops.cpp`, `Loops::evolution`, and `markDisjointOrs` in `ir/load.cpp` (#1760) | 160 (5) |
| Explicit-state search | `analysis/explicit_state.*`, `driver/bounds.h`, the driver route and its failure-bound hint, and the `--explicit-state-search` flag | 634 (1) |
| Static memory-safety proof | `analysis/memory_safety.*` and the driver shortcut | 269 |

About 2,150 lines of `src/` go. The unit tests of the removed code go with
it: `explicit_input_classes`, `explicit_input_provider`,
`explicit_failure_hint`, `explicit_state_arithmetic`, `explicit_state_runtime`,
`explicit_failure_routing.py`, `memory_safety` and `static_memory_safety.py`,
and the inclusive-bound case of `termination_assumptions`. Seventeen
regression tests passed `--explicit-state-search` or its `=false` form; the
flag is dropped from their RUN lines.

## Tests flipped

Each test whose expectations no longer hold is marked FUTURE with its current
verdict recorded, as `--mark` does. Counted in test files (RUN lines in
brackets):

| Area | Files | Runs | Verdicts now |
| --- | --- | --- | --- |
| Termination provers | 18 | 53 | UNKNOWN (SV-COMP answer) or the same TRUE without the old message |
| Induction heap shortcut | 4 | 8 | UNKNOWN |
| Loop-summary shapes | 35 | 63 | FAILED unwinding assertion under a fixed `--unwind`, or the same FAILED without the summary's output |
| Explicit-state search | 10 | 20 | UNKNOWN, or the same FAILED found at a different bound |
| Static memory-safety proof | 1 | 4 | UNKNOWN |

Every FAILED verdict in a test that expected SUCCESSFUL is an unwinding
assertion: the loop the summary replaced is now unrolled and the given bound
cuts it, so the run claims nothing about the property. The termination tests in
that group print UNKNOWN as their SV-COMP answer. No imported ESBMC test
changed: all 6,520 pass as before.

## What was kept, and why

The general termination routes stay: SCEV trip counts, the ranking synthesis,
the fixed stack cells of #1767 (`promoteFixedCells` and its checks), the
repeated-state non-termination check (#1811) and the checked-arithmetic lasso
search, which looks for any repeated state rather than a pattern. The helper
handling in the termination proof copy (inlining loop-free total integer
callees, replacing unused helper results by nondet values, and
`shareHelperExpressions`, #1314) also stays: it is a general simplification,
though it was written for one chain of helpers, so it is listed here as a
judgement call.

The header write set and havoc of #1798, the global pointer slots of #1800 and
the finite header choices of #1806 stay. So does the older printf and scanf
effect handling in the walker's own loop transition (`printfWrites`,
`printfEffects`), which models any constant format rather than one task's.

The basic pointwise array loop summary stays (one iteration at a nondet index,
the store's effect as a lambda), including a store loop with small bounded
inner loops (`boundedInner`) and the walker's evaluation of degree-two SCEV
recurrences, which SCEV produces for a single loop too. The invariant
generation (candidate templates, recurrences, differences, intervals, path
equalities, octagons, Andersen points-to, global pointer slots), the solver,
checks, memory model and witnesses, and the opposite-branch query grouping of
#1740 are untouched.

Follow-up issues: none yet; the BenchExec comparison decides.
