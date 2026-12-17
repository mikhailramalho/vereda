# Global reloads in NoOverflows-Memory (#1383)

I joined the NoOverflows-Memory XML from [Vereda
48519044651](https://github.com/mikhailramalho/vereda/actions/runs/48519044651)
to the no-overflow Memory XML from [ESBMC
48052252562](https://github.com/esbmc/esbmc/actions/runs/48052252562)
by suite and YAML name, keeping tasks where Vereda ran out of time or memory
and ESBMC answered correctly. All 72 have expected verdict true. Vereda
recorded 62 timeouts and 10 out-of-memory results. ESBMC's logs report 71
inductive proofs and one proof by the forward condition.

The first induction obstacle in each original Vereda log gives these groups.

| First obstacle at 7ce3aa8a | Tasks |
| --- | ---: |
| Write to an object that may hold pointers | 36 |
| Write base may be null or outside the program | 16 |
| External call in the loop | 13 |
| Loop nesting or multiple entries | 5 |
| Lifetime-changing intrinsic | 1 |
| Step runs but is inconclusive | 1 |

I replayed all 72 on main at 853b3bc54 and with this change. The original
largest group already finishes on main. The only remaining timeout,
array-memsafety-realloc/array-realloc-2, originally stopped at an external
call. On main its first induction attempt at k = 1 is inconclusive because
the step needs the identity of an allocation from an earlier iteration.
The base case spends 26.875 s walking and 12.340 s solving at k = 17,
then times out walking k = 19. IR preparation took 0.011 s. ESBMC's
inductive step at k = 3 slices 1001 assignments to 100 and proves the
remaining two conditions with a 0.033 s decision procedure.

The two checks are an increment under a strict upper bound and a subtraction
of one from the result. Both read a global counter. The comparison and
increment see separate loads. The subtraction reloads the counter after a
call. Entry-global promotion cannot reach these loads in a distinct function.
The range analysis needs the identity of these values, even though the loop
also does heap work.

For an overflow operand loaded from a defined integer global, look back
through single-predecessor edges for the last load or store. Accept only
simple direct accesses of the global's own type and an uncaptured address.
Under the walker's object model, no indirect write or opaque call has a
pointer to that storage. Exclude reserved model state, thread creation and
assembly and returns-twice calls throughout the module. Compute the transitive callers of every store, declining
the global if any writer has a non-call use. Stop the search at a possible
writer, indirect call or join. The local
search budget limits compile time and exhaustion yields no substitution.
With no possible intervening change, the earlier load or stored value denotes
the same integer. The existing overflow range checks and LLVM passes still
have to establish no wrap. No historical allocation assumption changes.

| Outcome | Main | With forwarding |
| --- | ---: | ---: |
| Proved during IR preparation | 57 | 58 |
| Proved by induction | 14 | 14 |
| Timeout | 1 | 0 |

The replay used sv-benchmarks eb5dbd4c217, each YAML's input and data model,
LLVM 23.1.6, Release, no-overflow.prp, --incremental-bmc --k-induction,
ten workers, a 60 s wall limit and a 6 GB address-space limit. Wall times
include compilation on a shared machine. The remaining task went from
60.006 s (killed) to 0.475 s (proved during IR preparation). The last
reported peak went from 2121 MB before the timeout to 32 MB.

The new ILP32 and LP64 tests require a proof during preparation for a
read-only call, and a reachable signed overflow when a transitive callee
writes the counter directly or through a pointer. A seventh test covers
an LP64 callee writing the global by name in inline assembly. An early
prototype only stopped at inline assembly in the immediate function
and missed this overflow. The module-wide exclusion preserves it.

Follow-up issues: none
