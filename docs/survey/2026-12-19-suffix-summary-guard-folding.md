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

The unchanged-guard shortcut now also requires that the body has introduced no
fresh symbolic inputs. This is the same structural condition already used by
the adjacent exact-count shortcut. Symbolic iterations keep the ordinary bound
schedule, allowing the suffix summary when the nested bound is sufficient.
Concrete iterations retain their shortcut. No condition depends on elapsed
time or a guessed input value.

The symmetric disjunction folding remains intact. The guarded pointer graph,
copy traversal, absolute-address metadata and summary lambdas are unchanged.
The correction preserves every escape guard and does not discard any execution.

An earlier explanation treated the missing diagnostic as an obsolete test
expectation. That was incorrect: dropping it removed the intended #1046
coverage. Both regression files retain their exact original contents.

## Final validation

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

Follow-up issues: none
