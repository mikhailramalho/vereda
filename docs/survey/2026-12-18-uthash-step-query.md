# Historical observations in sequential induction

The saved bisect identifies `3ca59f952` (#2064), parent `f0b5560ed`, as the
first regression. This investigation reused that result. The scheduler and
existing test expectations are unchanged.

## Query comparison

The example is `uthash_BER_test1-1.i`, ILP32, incremental k-induction,
valid-memsafety. With `--dump-smt-only --max-k-step 1`, the parent emits a
4,750-byte step query (135 DAG terms, 15 shared definitions, three declared
arrays, zero stores, six selects). Main emits 5,023 bytes (143 terms, 16 shared
definitions, three arrays, zero stores, six selects). Neither has quantifiers
or lambdas. These diagnostic options omit the ordinary inner-loop refinement;
this small difference does **not** explain the normal run.

A temporary, subsequently removed solver probe dumped the normal main query
with its active assumptions. The first property query after the refined
185-check walk has 342,275 bytes, 9,157 DAG terms, 1,569 shared definitions,
10 declared arrays, 246 array-valued definitions, 988 stores and 738 selects.
It has no quantifiers or lambdas. There are 37 preparatory guard queries before
it. In that instrumented run its solve took 6.387 seconds; repeated steps and
affine analysis then prevent the base from answering within 20 seconds.
The parent refuses the historical observation before this refined query.
Term counts intern expression DAGs after resolving printed shared definitions;
array declarations and array-valued definitions are counted separately.

## Cause and change

In #2064, `src/walker/walker.cpp:7107` permits GEPs on historical pointers.
Its old-read replacement at lines 10643–10648 follows links using independent
values. On current source, `coversHistory` is at line 8989 and the load
replacement is at line 12801. Crucially, ordinary historical loads are covered
only for unreach-call. Merging scalar observations by allocation-site tag would
be unsound: that tag can denote several generations with different contents.

Memory encoding expands symbolic accesses through `Memory::load`
(`src/memory/memory.cpp:3462`) and byte stores (`:3266`), including provenance
and address decoding. `headerPointer` (`:4316`) supplies the full old-link
domain. `havocHeader` supplies arbitrary byte and provenance arrays (`:4499`
and `:4508`). Following more GEPs expands read/store and bit-vector alias
constraints over those arrays. The provenance lambda is eliminated before
the dumped query: this is array alias complexity, not quantified reasoning.

At the existing uncovered-observation boundary (`src/walker/walker.cpp:8911`),
an incremental non-reachability step now declines an observation whose
per-generation size, lifetime or contents the transition cannot model. It
records missing history, logs the reason, adds a mandatory true unwinding cut,
and stops that walk before encoding its suffix or asking the feasibility
query. The cut also protects dump modes from accepting an unfinished walk.
The incremental wrapper records that the stopped walk cannot resume and does
not finish its leak checks. The exact base continues through the existing
driver. Reachability retains its covered operations and existing feasibility
test; it stops early only after that test already establishes missing history.

This is a conservative precision tradeoff at an unsupported observation, with
no timeout, size threshold or benchmark recognition. Historical link domains,
independent reads and allocation provenance are unchanged.

## Results and validation

Both sampled memsafety tasks and the memcleanup task return in under a second
with the change. The sampled unreach-call task still spends seconds in covered
historical reasoning: earlier runs returned SUCCESSFUL in 15–19 seconds, but
both main and the fix timed out in the final 20-second measurement. This
change does not restore its parent runtime.

All 33 entries from #2064's named benchmark gains retain SUCCESSFUL results.
The focused induction, affine, memory tracking, cleanup and historical tests
pass with existing expectations unchanged. The new ILP32/LP64 regression
checks that the base finds a concrete use after free after historical refusal;
its dump-mode run also checks that the unfinished step cannot prove safety.
A native AddressSanitizer/UndefinedBehaviorSanitizer run confirms the use
after free.

Follow-up issues: #2170
