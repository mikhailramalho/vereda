# Share analysis results on prepared IR

The driver's module cache owns lazy static facts. Candidate and recurrence
generation, race proofs and walks can reuse the same function's dominators
and loops. The function's library attributes can disable builtins, so
ScalarEvolution is shared only when LLVM reports identical library overrides.
The function and loop objects outlive the ScalarEvolution results. Property
filters, summaries, recurrence bindings and induction state stay local to
the pass that needs them.

A points-to graph is specific to its entry. Static race checking, the
protocol proof, invariant hints and the walker use the same policy for
uninitialized pointers. Pointer-byte observation has a different policy.
Only its final answer needs to live across walks. The thread-modular proof
works on a separate clone and resolves read-modify-write targets before
changing uses. It drops its private analysis before rewriting the clone.
The driver clears the shared cache before replacing or releasing the IR.

Intervals and octagons use the same direct integer-cell check. Octagons
still enforce their width limit. Ranking also follows constant field
offsets, excludes overlaps and audits all stores and assembly before
admitting a cell. Initial values, dominance of lifetime starts and local
initialization are required where the proof depends on them. The separate
global reachability analysis can admit disjoint cells even when another
field has an unsupported read, so it keeps its byte-level overlap policy.

## Measurements

I counted calls to PointsTo and ScalarEvolution constructors and to
LoopInfoBase::analyze with GDB on Linux x86-64, LLVM 23, Release, against
ab797da6b. Counts include IR preparation.

| Test | PointsTo | ScalarEvolution | LoopInfo |
| --- | --- | --- | --- |
| sc_wait_fields_race | 3 → 1 | 1 → 1 | 13 → 13 |
| kinduction_havoc_checked_set_safe | 1 → 1 | 3 → 1 | 18 → 12 |
| kinduction_havoc_indirect_safe | 0 → 0 | 0 → 0 | 3 → 3 |

The race test used no-data-race and the other two used unreach-call with
k-induction and max-k-step 12. The race was still detected and both
induction tests were proved. Nine interleaved runs per binary on the
same input IR, without GDB, gave median total times of 90 → 89 ms for
the race and 3.067 → 2.997 s for the checked pointer set. Median peak
memory was 48 → 49 MB and 79 → 79 MB. These measurements show less
repeated analysis. They establish no clear wall-time gain.

The broad regression selection covered induction, termination, ranking,
race and thread checks, intervals and octagons. 4,575 cases passed and
58 FUTURE cases were skipped. Two native SC binaries were initially
absent and both passed after building them. A final selection after
releasing the pointer-byte graph and avoiding ScalarEvolution in loop-free
functions included those two binaries and the memory reuse tests.
741 tests passed, six FUTURE cases were skipped and none failed.

Follow-up issues: none.
