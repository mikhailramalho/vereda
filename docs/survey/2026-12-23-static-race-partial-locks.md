# Race proofs through partial locks, nested threads and condition variables

The static race proof (`src/analysis/race.cpp`) and the race mode of the
thread invariant (`src/analysis/thread_invariant.cpp`) both stopped at the
first construct they did not know. The nightly run at 60 s left 171 tasks
that are free of races unsolved. I logged every reason for refusal on these
tasks, not only the first, and widened both proofs where the count was high.

## Static proof

Two paths may now meet with different locks: the proof keeps the locks held
on both. A helper may return with other locks than it was called with. RacerF
keeps the set of lock sets held in each context instead (Tomáš Dacík and Tomáš
Vojnar, "RacerF: Data Race Detection with Frama-C (Competition Contribution)",
TACAS 2025, doi:10.1007/978-3-031-90660-2_20). It gives no formal guarantee, so
the rules below are our own.

- After a join, an unlock may name a mutex that is no longer in the set. A
  mutex that some thread may unlock without surely owning it then protects
  nothing anywhere.
- A mutex whose address is not one known place protects nothing, but no longer
  ends the proof. Ordinary accesses must still keep off its bytes, and an
  unlock through such an address removes all locks in the objects it may name,
  and the proof stops trusting them.
- Helpers and workers may create and join threads. Two accesses are ordered
  through the nearest thread that created both sides, which must run once. A
  joined thread covers its own children only if it joins each of them on every
  path to its return and nothing calls `pthread_exit`.
- A join names the thread whose create wrote the handle into the same local
  slot. The slot must be the create's handle argument, and its address may go
  nowhere else, or another store could change the handle (#2591).
- A wait on a condition variable releases its mutex and takes it again. No
  access lies between, so the lock set after it is the one before it. The
  condition variable counts as an atomic access.
- Storage is private to a thread when only that thread runs its allocation,
  only that thread touches it, and no object holds its address. This now
  covers heap blocks, and no longer fails because an unrelated object has
  unknown contents: a pointer read from such an object has no complete
  targets, so its use already ends the proof.
- Workers may have no parameter.

## Symbolic indexes

Two threads may touch different fields of array elements chosen by a symbolic
index. The proof keeps the field's offset within the element size, the stride.
An index times the stride can wrap at 32 or 64 bits. Preparation removes the
flags that would say it does not, so the proof assumes nothing about it. An
element of 12 bytes shows the danger: some index times 12 wraps to 4, the
offset of the next field. My first version trusted the stride and certified a
racing program of this kind in LLVM IR.

Now the proof adds up the largest magnitude of each index times its scale, and
the constant offsets, from the object to the access. If the sum stays below
half the address space, and the object is smaller than that, the sum cannot
wrap and the whole stride holds. Otherwise only the power of two in the stride
holds, because a wrapped sum keeps its remainder modulo a power of two.

`src/analysis/index_range.cpp` finds the magnitude from branch conditions, loop
trip counts, and calls that return only if an argument is not zero, which
covers the usual `assume_abort_if_not`. For such a call it checks the callee:
with the argument zero, no path may reach a return.

The argument may be a phi of several tests. At a loop header a phi can hold a
test of the index from the round before, which says nothing about this one, so
a phi counts only below the block that defines the index. An earlier version
missed this and certified a racing program
(`data_race_rules_index_stale_false.ll`).

## Protocol invariant

The race mode refused every condition variable, although the step function
already models a wait as a release and a later acquire that needs no signal.
It now accepts a global condition variable that only condition calls use, with
any initialization before the first thread. Three more changes keep exact
values: a small integer passed as the thread argument, a cell written by
`atomic_exchange`, and a switch whose selector only takes values that have a
case. A race proof also does not need assertions to hold, so it follows the
body of `reach_error`, and `__assert_fail` ends the program.

## Measurements

60 s and 8 GB for each task, against main d17259f44.

| Tasks free of races, of the 171 unsolved | Main | Now |
| --- | ---: | ---: |
| Static proof | 0 | 30 |
| Protocol invariant, where the static proof fails | 0 | 20 |

The 50 tasks are 21 in pthread-protocols, 16 in goblint-regression, 7 in
weaver and 6 in pthread-ext. Main times out on all of them. The slowest now
takes 6.4 s.

The static proof tried on its own, one part at a time, proves 12 of the 171
with unknown mutex addresses, 5 with joined lock sets, 4 with nested creations,
4 with workers without parameters and the marker for uninitialised pointers, 2
with condition variables and 1 with private storage. Together they prove 30.

Trusting the power of two alone, without the index ranges, loses eight of the
30: 32-bit arrays with elements of 28 bytes, an `int` and a mutex.

Over all 919 race tasks that are free of races, the static proof certifies 658
instead of 609, and loses none. Neither proof certifies any of the 311 racing
ones.

The protocol invariant runs only when the static proof fails. On the 519 race
tasks where both fail, all their runs together grow by 5 s, with 5 s at most on
one task. A sample of 180 thread tasks that main solves kept its verdicts.

## Tests

Each new rule has safe programs that one of the two proofs must certify, and
racing ones that neither may (`tests/vereda/data_race_rules_*`). When I took
out one condition at a time, a racing test was certified in 15 of 18 cases. The
other three: the joined set of several return blocks, which clang's single
return block hides; one of two overlapping checks for a published local; and
the domain of an exchanged value. ThreadSanitizer shows the race in most of the
racing tests. For `foreign_unlock`, `private_escape` and `private_union`
neither it nor the bounded walk does, so these rest on the argument above.

## Limits

Both proofs still refuse arrays of thread handles, casts between integers and
pointers, and unknown callees. The static proof refuses `thread_local` data,
taking a mutex already in the set, and atomic sections that differ where paths
meet. It treats a heap block as one whole. The protocol invariant refuses
`pthread_cond_timedwait`, condition variables inside structures, and any
destroy call.

Joining lock and data addresses, so that each element's own mutex protects
it, would add nothing on these tasks: the ones with a mutex in each element
also hold a global one. Signed thresholds for widening were measured in
`2026-12-19-thread-widening.md`.

Follow-up issues: none.
