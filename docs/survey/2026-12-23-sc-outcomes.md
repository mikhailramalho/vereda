# Comparing finite SC outcomes with enumerated schedules

On d17259f44 the verifier and an independent interleaving search agreed
on 90 reachable read tuples across 16 generated programs. They also
agreed that no other tuples were possible. The new sc_outcomes test
took 10.2 seconds locally in a Release build with LLVM 23 and Bitwuzla.

The search in tests/sc_outcomes.py starts both cells at zero and takes
one whole step of any unfinished thread. A read takes the current value.
A conditional write uses the thread's previous read. The verifier sees
C with sequentially consistent atomic cells and private result slots
observed after all joins. Each run checks one negated assertion per
expected tuple and one disjunction of the whole set under --multi-property.
Removing a reachable tuple and inserting an impossible tuple in two
local mutations each failed the test.

| Program | Tuples per creation order |
| --- | ---: |
| Publish and read in reverse order | 3 |
| Atomic writer and atomic observer | 2 |
| Crossed writes followed by reads | 3 |
| Store enabled by another read | 9 |
| Two stores of the same value | 6 |
| Pointer fixed to x | 6 |
| Pointer fixed to y | 5 |
| Symbolic pointer with its choice observed | 11 |

Reversing thread creation changes event construction but leaves these
sets unchanged. All workers can wait to start until after the last
creation. The symbolic pointer stays fixed for the entire execution.
These results concern finite SC executions only.

## Blocking

A separate local enumerator tracked each thread's next instruction and
the owner of one mutex. A failed trylock advanced immediately. Thread
return left a held mutex locked. Main return and process exit stopped the
execution. A deadlock required a live thread and no enabled transition.
The enumerator and --deadlock-check agreed on all 70 programs.

The first 56 crossed seven main programs with eight workers. Main either
held the mutex over spawn and released before or after join, acquired
after join, acquired after spawn with or without release before join,
returned after spawn, or just joined. Workers acquired and returned,
released unconditionally or conditionally, acquired twice, tried the
lock, exited, or exited after acquisition or trylock. The other 14 added
a third worker with seven choices including exit, trylock and blocking
acquisition. One family let the first two workers release unconditionally
and conditionally. The other had main hold the lock over all three joins,
with a blocking first worker and a second worker using trylock.

The regression pair varies coverage of a finite loop preceding release.
For a loop of one to three iterations, bounds 1 through 3 gave UNKNOWN
and bounds 4 and 5 gave SUCCESSFUL in the initial probe. The suite checks
bounds 2 and 4. All 30 focused SC and deadlock tests passed.

Follow-up issues: none
