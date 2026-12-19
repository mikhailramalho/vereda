# Suffix summaries after symmetric guard folding (#1046, #2245)

## Cause

The suffix replay regressions require an array summary followed by an
incremental-BMC checkpoint and replay. Their summary-message expectations are
part of the behavior being tested and remain identical to main.

Tracing summary decisions showed that the outer loop is initially recognized,
but its summary is refused while the current bound cannot complete the nested
loop. At bound 2 the existing unchanged-guard shortcut then executes every
remaining outer iteration. There is no outer suffix left to summarize when
the bound grows. No new finite-window execution path was added by this PR.

A controlled comparison replaced only Terms::lor with its pre-PR implementation,
leaving the memory rewrite and provenance metadata intact. This restored the
summary at begin=2 and the summary diagnostic during subsequent replay. The
new symmetric disjunction folding makes the outer reachability guard collapse
to its entry guard, which activates the existing shortcut even though the body
creates fresh nondeterministic values.

## Correction

The initial correction required an unchanged global symbol count. That was
too broad: memory encoding can introduce auxiliary symbols during deterministic
execution, and loops with summaries disabled can legitimately fold through
fresh nondeterministic stores. Five folding regressions exposed this mistake.

The summary attempt now communicates one specific refusal to the loop walker:
a summary with nondeterministic body inputs was recognized, but the current
bound cannot complete a nested loop. Only that deferred summary suppresses the
unchanged-guard shortcut, preserving a suffix for a later bound. The matcher's
existing nondeterminism flag describes calls in the audited body and callees;
it does not count encoding symbols.

Deterministic bodies retain folding. Induction walks and walks with summaries
disabled do not set the deferral flag. Other summary refusal reasons also leave
folding available. Once the nested bound suffices, the walker retries the
remaining summary admission checks. No condition depends on elapsed time, a guessed input value,
or the number of generated symbols.

The symmetric disjunction folding remains available for reachability joins.
The guarded pointer graph,
copy traversal, absolute-address metadata and summary lambdas are unchanged.
The correction preserves every escape guard and does not discard any execution.

An earlier explanation treated the missing diagnostic as an obsolete test
expectation. That was incorrect: dropping it removed the intended #1046
coverage. Both regression files retain their exact original contents.

## Validation before folding-admission refinement

The four original suffix replay cases pass at both pointer widths, with their
summary-message expectations unchanged. A direct 64-bit run shows the summary
diagnostic at bounds 4 and 8 and returns SUCCESSFUL.

Both named CTest selections completed under one 295-second limit: the memory
selection had 1035 executed passes and 69 skips in 72.44 seconds;
the summary/array-loop selection had 337 executed passes and 20 skips
in 32.37 seconds. There were zero failures. Native sanitizer replay retained
its unrestricted address space; each verifier retained its own memory limit.

All 164 recorded FALSE verdict probes preserved their exact PR verdicts. The
issue reproducer remains SUCCESSFUL. The four memcpy verifier runs passed,
and sanitized native executions again matched both expectations at 16 and
20 iterations.

## Validation of refined folding admission

The five folding regressions all failed with the blanket symbol-count check.
With the specific summary deferral they all pass, preserving their bound-1
and no-inductive-step expectations. The four original suffix replay runs also
pass with their mandatory summary diagnostic. This focused run completed in
5.29 seconds with nine passes.

The named folding/summary/opaque/escape selection completed in 75.58 seconds
under a 295-second limit: 726 selected cases, 685 executed passes, 41 skips,
and zero failures. This includes all four memcpy runs and sanitized witness
replay. No test headers or expected verdicts changed.

All 188 recorded review configurations preserve their exact PR verdicts,
including 164 FALSE cases and 24 TRUE cases. The issue reproducer remains
SUCCESSFUL. The escape graph, provenance guards and symmetric disjunction
folding are unchanged.

## Solver formula refinement

Symmetric reductions are now explicit in Terms::joinGuards for memory graph
conditions. Ordinary Terms::lor keeps main's formula shape after a floating-point
solve-time regression was isolated to the global reductions. The specific
nondeterministic-summary deferral and all folding/summary expectations remain
intact. See [the solver-cost analysis](2026-12-19-reachability-disjunctions.md).

Follow-up issues: none
