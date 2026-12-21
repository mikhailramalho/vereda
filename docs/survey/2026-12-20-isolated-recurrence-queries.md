# Isolate recurrent-set closure queries

A closure formula mentions fresh machine-integer roots and a total scalar
transition. Prefix assertions are unnecessary for proving it. Copy its scalar
DAG into an independent solver of the selected backend, using a typed map of
all roots. Rebuild constants and recorded scalar operations exactly; refuse
unknown leaves, arrays, and unsupported expressions. No prefix assertion or
backend expression handle crosses the solver boundary.

Check closure in that solver, then discard vacuously closed empty sets there.
Only a nonempty closed candidate asks the walk solver about reachability.
A satisfiable reachable candidate records the existing nontermination claim
and ends candidate processing. Unsatisfiable reachability leaves later
candidates available. Neither timing nor a search deadline selects a verdict.

The same DAG copier implements simultaneous substitution in one traversal.
It returns mapped roots without traversing their replacements, so exchanging
two header phis remains simultaneous. Duplicate templates are queried once.
The dynamic ring at length seven generated 1,135 candidates, beyond the later
refinement stage's 128-candidate limit. Retain the full previous template
family, including constraints on counters that feed a guard through another
phi. Each SAT closure model supplies one concrete value per root. Evaluate the
remaining candidates at that point using the scalar DAG copier and constant
folding; only a candidate whose own G(s) AND NOT G(F(s)) is true is discarded.
That valuation witnesses failure of closure, so this elimination cannot discard
a closed candidate. Backend model reads are limited to the roots, avoiding
repeated preprocessing of compound terms. Unavailable values leave dependent
candidates for their own queries. This reduces solver calls without narrowing
the candidate domain.

The attempted-loop set belongs to the checkpoint alongside the claims. A
rollback that drops a claim also restores the earlier attempt set, allowing
replayed loops to certify a set again. Immediate checkpoints execute no suffix
and retain both their existing claims and attempt state.

A C++ regression checks transfer between independent solvers with contradictory
prefix assertions, simultaneous exchanges, unknown-leaf and array refusals,
a set claim in a sequential loop surviving repeated checkpoint resumes,
and a bound on a counter that reaches the guard through a lagging phi.

Three interleaved repetitions of every dynamic-ring RUN configuration preserve
the verdict and repeated-state certificate. At length seven the repaired branch
takes about 0.27 seconds and 47–48 MB, compared with about 1.3 seconds and 117 MB
before the fix. Merged main takes about 0.16–0.17 seconds and 41–42 MB. No ring
configuration crosses the benchmark script's regression margins.

All 27 original gains remain, including 22 of the 26 input-range tasks, and all
60 TRUE controls remain TRUE. All recorded reviewer-probe verdicts remain;
the three new-only FALSE cases stay FALSE in both data models. The final
termination-focused selection has 1,330 passes, 189 FUTURE skips and no failures.
The full CTest inventory has 12,943 passes and 2,669 non-core skips
(2,610 FUTURE and 59 KNOWNBUG), with no CORE skips. Two unrelated imported
tests exceed the prescribed 295-second cap: github_939 (FUTURE) and
is_pointer_invariant_list (KNOWNBUG). All 20 CI guard mutations are caught.

The reviewer's 140-task TRUE sample has identical outcomes on merged main and
the repaired branch: 99 TRUE and 41 timeouts at 60 seconds. On the jointly proved
tasks, summed per-task wall times are 38.53 seconds for main and 37.24 seconds
for the repaired branch; the median repaired/main ratio is 0.99. No time or
memory regression margin from the benchmark script is exceeded.

Follow-up issues: none
