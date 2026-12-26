# Thread-local facts and synchronization in two proof paths

## Protocol invariant

Returning from a nonrecursive call copies the return value to the caller,
then drops the callee's numeric facts and differences. Exiting a thread
drops its thread-local facts. Both operations preserve shared cells,
other threads, the handle map and lock ownership.

Shared cells now have a global and byte offset. The access must cover a
whole scalar or one complete integer array element. Dynamic offsets,
partial accesses and out-of-bounds elements decline the proof. Known
distinct offsets within the same array are disjoint because all admitted
accesses have the element width. Finite observations keep separate
snapshots of each element. No array length or protocol name enters the
proof.

A compare-exchange is one step with an old value and success bit.
Success writes the replacement, failure leaves memory unchanged, and
weak operations can fail on equal operands. Both orderings must be
sequentially consistent with system scope. Assumptions refine their
condition on the passing path. A busy trylock returns Linux EBUSY and
continues without acquiring ownership. A blocking lock still waits.

## Thread-modular sequential induction

The separate overflow and memory-safety proof already admits
interference between reads. Removing atomic markers and allowing
waits to continue admits extra schedules. Returning arbitrary integers
keeps both trylock outcomes. Only successful proofs are used, with
the SC walk responsible for all counterexamples and blocking behavior.

The abstraction requires whole zero-initialized POSIX objects, refuses
ordinary writes to synchronization storage and includes both objects
of a condition wait in the opaque writes. A timed wait retains its
deadline check in the full memory-safety path. Sanitizer calls stay in
the module so their checks still execute.

## Validation

These are individual 64-bit runs at unwind three on LLVM 23. The
baseline is 47bbd4a0c. Times are verifier seconds under concurrent load.

| Race fixture | Baseline | Changed |
| --- | --- | --- |
| Peterson flags in an array | UNKNOWN 6.48 | TRUE 0.041 |
| Same flags read in non-inlined helpers | UNKNOWN 7.53 | TRUE 0.052 |
| Strong compare-exchange lock | UNKNOWN 1.32 | TRUE 0.012 |
| Trylock followed by an assumption | UNKNOWN 0.041 | TRUE 0.010 |

Swapping Peterson's entry stores, writing on a failed compare-exchange
and writing after a busy trylock all still give FALSE_DATARACE.
The sequential proof handles the combined condition, mutex and atomic
section fixture. The overflow and out-of-bounds twins still reach the
full walk and give FALSE_OVERFLOW and FALSE_DEREF respectively.

The first invocations of 55 existing tests had identical verdicts.
Summed wall times were 17.11 s and 16.96 s and maximum peak memory was
61 MB in both runs.

All 1,164 selected protocol, race, SC and pthread tests passed, excluding
the separate native groups. All 20 new invocations passed again after
moving the flag reads into helpers. Each twin runs on both widths.

Follow-up issues: none.
