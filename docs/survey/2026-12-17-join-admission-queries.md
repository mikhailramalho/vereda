# Separate thread admission obligations

Main finds the signed addition overflow at the second join in
`thread_join_int_result_false.c`, at bound one. It does not need another
unwind or a worker arithmetic failure. The worker addition is unsigned;
the failing operation is the signed addition to `sum` in main.

The join-results change removes the old shared-object restriction on
observed returns and exempts integer recovery from the pointer publication
audit using guarded equality with joined results. Before property solving,
the walker must prove the remaining storage admission obligations. With no
heap allocations these were combined into one disjunction, including
pointer publication, shared reads, and spawn-argument lifetime. The old
return restriction also constrained the formula used in these queries.

Check admission obligations separately, using the same solver, with pointer
publication first and accesses in reverse construction order. This extends
the existing treatment of heap accesses to programs without heap storage.
Unsatisfiability of every disjunct is equivalent to unsatisfiability of their
union. No program constraint, result restriction, or property check is
removed. A satisfiable or unknown obligation still rejects admission.

Timing individual admission queries isolated the two cast-publication
queries: 4.898 s and 2.145 s, versus under 0.1 s for all other obligations.
The private output-cell load obscures exact term identity. Recognize its
provenance in the IR: the pointer cast consumes a pointer load from the
join's exact output address, the join precedes that load in the same block,
and no instruction between them may write memory. The join model already
requires private scalar output storage, and its continuation requires
completion. Thus the load recovers that join's result. Search the dynamic
join ledger in reverse order, restricted to the same thread, so repeated
loop visits use the latest join. Rejecting an intervening writer is
conservative even when that writer targets unrelated memory.

This removes the numeric alias query for direct result recovery. All other
casts retain the original guarded equality audit. No solver result or time
threshold selects the simplification. This checks output provenance rather
than imposing a restriction on worker results.

Median of three runs per binary and width, one CPU per verifier, with an
8 GiB address-space limit. Wall includes the Python front end and compilation.
Local runs are slower than CI, so the paired comparison matters.

| Width | Test | Main wall / walk (s) | Change wall / walk (s) | Verdict main → change |
|---|---|---|---|---|
| 32 | integer false | 3.614 / 3.364 | 0.310 / 0.063 | FAILED → FAILED |
| 32 | integer safe | 2.624 / 2.303 | 1.130 / 0.064 | UNKNOWN → SUCCESSFUL |
| 64 | integer false | 3.808 / 3.597 | 0.360 / 0.065 | FAILED → FAILED |
| 64 | integer safe | 2.044 / 1.798 | 1.796 / 0.065 | UNKNOWN → SUCCESSFUL |

All eight `sc_join_*` and `thread_join_*` tests retain their PR verdicts at
both widths: 16 focused CTest cases passed. No new C test was added.

The two full-label partitions and a continuation for the interrupted second
partition covered all 7957 cases: 7812 passed after rerunning nine native
helpers with the address-space cap applied only to verifier children, and
145 were skipped by the existing harness. The native SC helper also passed
alone without the sanitizer-incompatible virtual-address cap. Native 32-bit
replay remains unavailable where the existing helpers lack a sanitizer
runtime; both verifier widths ran.

Follow-up issues: none
