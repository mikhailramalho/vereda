# Close the gaps in the pointer graph

The pointer graph (`src/analysis/andersen.cpp`) gives each pointer a set of
objects and says whether the set is complete. Its rule: a pointer of unknown
value may point only to objects that have escaped. So whatever the graph does
not follow has two duties: the value read back is unknown, and the pointer
that went in escapes. The static race proof, the thread proofs, the loop
write sets and the walker trust a complete set.

A review of a prototype that dropped indirect-call arms by this graph found
places where one of the two duties was missing. The prototype was not adopted;
these are its graph fixes alone.

## The gaps

| Gap | What was missing | Wrong verdict on main |
| --- | --- | --- |
| Thread argument passed as a number | the worker's parameter stayed a complete, empty set | yes: the static race proof gave TRUE |
| Start routine through a pointer whose targets are known before its `pthread_create` is scanned | the routine was never started in the graph | none found |
| Result of a thread, by return or `pthread_exit` | did not escape, though `pthread_join` reads it as unknown | none found |
| Pointer result of a function unknown code may call | did not escape | none found |
| Pointer passed where the callee takes a number, or of another type | did not escape | none found |
| Pointer result read by a call of a number type | did not escape | none found |
| Operand bundles | pointers in them did not escape | none found |
| Pointers put in aggregates and vectors, and through any instruction with no rule | did not escape | none found |
| Pointer inside a constant operand that is no pointer | did not escape | none found |
| Constant kinds not followed, such as an alias | the named object did not escape | none found |
| Old value of a pointer `cmpxchg` | the slot was not read | none found |
| Reading a node's object list while wiring calls or escaping | the list could grow and move under the loop | heap use after free under ASan |

The one wrong verdict needs a declaration of `pthread_create` whose last
parameter is a number. Then no pointer reaches the worker's parameter in the
IR, the graph called it a pointer to nothing, and the proof accepted a worker
that writes a global the main thread writes too. ThreadSanitizer reports the
race in every 64-bit run. The program disagrees with `pthread.h`, so C leaves it
undefined, though it runs as written. Both widths gave the wrong TRUE. The
walker crashed on the same call; it now refuses the signature.

The other gaps were tried for a wrong TRUE from the static race proof and a
wrong k-induction proof, on both widths: a struct returned by value, a
function called through a pointer made from a number, a compare-exchange and
a joined thread result, each used to point a global pointer at a second
variable. Every race attempt ended FALSE and every loop attempt ran out of
time, on main as after the change. The reason is the same in each: to use
such a pointer the program must read or write through an unknown pointer, and
the race proof and the thread proofs refuse the whole program then, while the
induction step does not take its memory from the graph alone.

A thread's result now escapes only when some `pthread_join` asks for a
result, or `pthread_join` is used other than as a direct callee. Without that
limit every worker that returns its argument would lose its targets.

One exemption from the prototype is left out: calls to the checks that the
IR stage inserts still make their pointer arguments escape. Nothing on main
needs them exempt.

## Measurements

The static race proof accepted 609 no-data-race tasks in the nightly run of
2026-12-24. It accepts the same 609 after the change.

200 tasks main solves, drawn at random from that run (1 to 40 s there), 60 s
each, main and the change one after the other on a loaded machine:

| | Tasks | Solved, main | Solved, change | Time, main | Time, change |
| --- | ---: | ---: | ---: | ---: | ---: |
| Device drivers | 70 | 67 | 68 | 521 s | 598 s |
| Concurrency | 70 | 59 | 59 | 880 s | 946 s |
| Loops and heap | 60 | 54 | 54 | 570 s | 571 s |

Times are summed over the tasks with the same verdict on both sides. Four
tasks differed, two each way: the `amdgpu` driver (TRUE on main, a crash
while loading after the change), `09-regions_09-arraylist` (TRUE, then no
verdict), `rc-core` and `fib_safe-12-racy` (no verdict, then FALSE). Each was
run again, the first two three times: both sides gave the same verdict every
time, within 2 s of each other, and the crash did not come back. So no
verdict changed, and the load hides any time difference of this size; the
pull request's benchmark job is the better measure of time.

## Tests

`tests/andersen.cpp` has one case per gap; each fails on main's graph, the
last one under ASan only. `data_race_thread_argument_number_false.c` is the
wrong verdict, and `data_race_join_result_false.c` keeps the joined result
unknown.

Follow-up issues: none
