# Pointer-array writes in the seq-pthread induction step

## What the scheduler stores

In sv-benchmarks 7512b3bc770, main initializes each element of the automatic
array `__CS_cp___CS_thread_lockedon` with
`(unsigned char *)(void *)__VERIFIER_nondet_ulong()`. Each call can produce a
different machine word. The store precedes the dispatches and the assumptions
that equate the completed round with the guessed state of the next round.
Restricting the stored words to addresses of lock objects would remove
possible header states before those assumptions have executed.

| Input | Array dimensions | Store line in the verifier input |
| --- | --- | ---: |
| cs_szymanski | 3 × 3 | 825 |
| cs_dekker | 3 × 3 | 807 |
| cs_dekker_unfair | 3 × 3 | 807 |
| cs_lamport | 3 × 3 | 877 |
| cs_queue-1 | 2 × 3 | 1165 |

The first four comprise the [callee-loop survey](2026-12-12-callee-loops-several-entries.md)
cohort. Issue #1616 also names cs_queue-1. The scheduler has a separate
thread dispatch array, `__CS_thread`. For example, cs_szymanski stores
`main_thread` in its first slot and a thread entry function in the slot
selected during thread creation. Those stores do not determine the contents
of the lock-state array.

## Checked finite stores

For direct stores to a pointer array, the walker enumerates complete,
pointer-aligned slots that a store can reach. It checks the allocation size,
index signs, scales and wraparound. It collects the complete object and offset
of each possible stored pointer through selections and phis. Each slot also
includes its own entry alternatives, using the same pointer-choice traversal
as a loaded link. Integer-derived nondeterministic values fail the stored-value
audit. The direct-store path requires bounded indices provable from constants,
zero extensions or masks. It declines unknown entry contents, unresolved
aliases, partial writes, calls with memory effects and uninitialized-byte
checking.

At an arbitrary header each affected slot can retain its original storage or
receive one of its possible pointers. Each slot makes its choice independently.
The walker compares the result for each slot written in isolation with a load
after the full memory update. On the actual back edges it asks whether any
reached slot can contain a pointer outside its set. Only an unsatisfiable
violation justifies using the transition. A satisfiable or undecided
obligation leaves the transition unavailable.

## Protocol relation

In copies of each input, the fixed initializer was expanded in source
order, retaining each nondet call and the final values of both loop counters.
For cs_queue-1 this includes both 20-element initializations. A diagnostic
binary printed the solver's model for the first violated step obligation with
the existing counterexample printer. Each k=1 obligation was satisfiable on
the final reach-error assertion. The assignments in these abstract executions
show which thread set the flag.

| Input | Assignments in the abstract model | First error |
| --- | --- | --- |
| cs_szymanski | thr2 sets its flag to 4 in round 2, then writes `x[1] = 1`. thr1 had written `x[2] = 0`. | thr2 checks the marker in round 2 and sets the error at line 781. |
| cs_dekker | thr2 raises `flag2[2]`, then writes `x[0] = 1`. Round 2 still has marker 0. | thr2 sets the error at line 763. |
| cs_dekker_unfair | thr1 raises `flag1[2]`, then writes `x[1] = 0`. Round 2 has marker 1. | thr1 sets the error at line 720. |
| cs_lamport | main dispatches thr2 in round 2. thr2 writes `X[0] = 1` and later tests in round 2, where the marker is 0. | thr2 sets the error at line 833. |
| cs_queue-1 | t2 is born and dispatched in round 1, then executes its consumer loop in round 0. Its call to dequeue reads 0 from the queue. | t2 takes the payload comparison's error branch at line 1090. |

A relation that excludes **each recorded model** is that the current round at
every point in a dispatch is at least the round at every earlier point in
that same dispatch. In particular it is at least the dispatched thread's
birth round. The only intra-dispatch update adds an unsigned byte after
checking the promoted sum against the round count, so it cannot wrap. Main
explicitly resets the round when it dispatches the next thread. A global
monotonicity assumption across dispatches would therefore be wrong.

For the mutual exclusion assertions, a fuller protocol invariant would relate
the interval between each thread's marker store and test to the agreed round
state. Thread 1 must still see marker 0 and thread 2 marker 1. The
protocol flags must exclude the peer's marker write during that interval.
For the queue, while the consumer owns the mutex and the dequeue phase is
enabled, the head payload must agree with the corresponding producer entry
in `stored_elements`. Such agreement excludes the actual C comparison
`(!dequeue(...)) == stored_elements[round][i]` for every integer payload.

The existing candidate terms can name a header phi, a scalar integer global,
or a dominating invariant value. The round-history relation needs an entry
value retained across each abstracted loop in the same dispatch. The fuller
protocol relations also need round-indexed array cells and the thread's
control location. Neither the necessary snapshots nor those indexed terms
are present in the candidate representation. No protocol invariant was added
or assumed. Excluding the five recorded assignments does not establish that
every other step model is excluded.

## Measurements

Both runs use the YAML unreach-call property and data model, incremental BMC,
k-induction and a 60-second wall limit including compilation. The comparison
is main at bd20445e against the trial on main at 3eaf3c735. The 30 extra
inputs come from the sorted expected-TRUE YAML paths in seq-mthreaded and
seq-pthread after excluding the five named tasks, using Python
`random.Random(1616).sample(paths, 30)`. The machine was loaded during parts of the measurement, so times are
guides only.

All five named inputs timed out in both runs. Main at bd20445e reported
the entered-once loop-shape refusal. With the trial the first refusal
was the pointer-array audit at the nested destination GEP, before the value
audit. Even a proof of an in-bounds destination would leave the unrestricted
right-hand side. No original input produced an inductive counterexample.
Four edited runs were in the base solver at the deadline. Szymanski's last
message came from walking dispatch at bound 15.

| Task | Baseline verdict | s | Last k | Edited verdict | s | Last k |
| --- | --- | ---: | ---: | --- | ---: | ---: |
| seq-pthread/cs_szymanski | timeout | 60.02 | 13 | timeout | 60.01 | 15 |
| seq-pthread/cs_dekker | timeout | 60.01 | 7 | timeout | 60.01 | 9 |
| seq-pthread/cs_dekker_unfair | timeout | 60.01 | 9 | timeout | 60.01 | 9 |
| seq-pthread/cs_lamport | timeout | 60.00 | 5 | timeout | 60.00 | 5 |
| seq-pthread/cs_queue-1 | timeout | 60.00 | 7 | timeout | 60.01 | 7 |

The seeded draw contains 27 seq-mthreaded and three seq-pthread inputs. The baseline gave 15 TRUE verdicts and 15 timeouts. Every edited verdict and timeout matched its baseline task.

| Task | Baseline verdict | s | Last k | Edited verdict | s | Last k |
| --- | --- | ---: | ---: | --- | ---: | ---: |
| seq-mthreaded/rekcba_nxt.2.M4-1 | timeout | 60.00 | 1 | timeout | 60.01 | 1 |
| seq-mthreaded/pals_lcr-var-start-time.6.ufo.UNBOUNDED.pals | TRUE | 49.24 | 15 | TRUE | 58.50 | 15 |
| seq-mthreaded/rekcba_aso.1.M1-2 | timeout | 60.00 | 1 | timeout | 60.00 | 1 |
| seq-mthreaded/rekcba_aso.1.M4-1 | timeout | 60.00 | 1 | timeout | 60.00 | 1 |
| seq-mthreaded/pals_lcr.4.ufo.BOUNDED-8.pals | TRUE | 0.46 | 9 | TRUE | 0.44 | 9 |
| seq-mthreaded/rekcba_ctm.2-2 | timeout | 60.00 | 1 | timeout | 60.00 | 1 |
| seq-mthreaded/pals_lcr.3.ufo.BOUNDED-6.pals | TRUE | 0.28 | 7 | TRUE | 0.22 | 7 |
| seq-mthreaded/rekcba_ctm.3-1 | timeout | 60.00 | 1 | timeout | 60.00 | 1 |
| seq-mthreaded/pals_lcr.5.ufo.UNBOUNDED.pals | TRUE | 5.57 | 13 | TRUE | 4.32 | 13 |
| seq-mthreaded/pals_lcr.8.ufo.UNBOUNDED.pals | TRUE | 40.54 | 19 | TRUE | 37.05 | 19 |
| seq-mthreaded/rekcba_nxt.1.M4-1 | timeout | 60.00 | 1 | timeout | 60.00 | 1 |
| seq-mthreaded/rekcba_nxt.2.M1-2 | timeout | 60.00 | 1 | timeout | 60.00 | 1 |
| seq-mthreaded/pals_lcr.5.ufo.BOUNDED-10.pals | TRUE | 1.09 | 11 | TRUE | 0.68 | 11 |
| seq-mthreaded/rekcba_nxt.3.M1 | timeout | 60.01 | 1 | timeout | 60.00 | 1 |
| seq-mthreaded/pals_lcr-var-start-time.4.ufo.BOUNDED-8.pals | TRUE | 1.85 | 9 | TRUE | 1.72 | 9 |
| seq-pthread/cs_peterson | timeout | 60.01 | 17 | timeout | 60.00 | 19 |
| seq-mthreaded/rekh_nxt.3.M1 | TRUE | 4.19 | 1 | TRUE | 2.60 | 1 |
| seq-pthread/cs_time_var_mutex | TRUE | 2.69 | 5 | TRUE | 2.19 | 5 |
| seq-mthreaded/pals_lcr.6.ufo.BOUNDED-12.pals | TRUE | 3.21 | 13 | TRUE | 2.27 | 13 |
| seq-mthreaded/rekcba_aso.2.M4-2 | timeout | 60.01 | 1 | timeout | 60.00 | 1 |
| seq-mthreaded/pals_opt-floodmax.3.ufo.BOUNDED-6.pals | TRUE | 0.64 | 7 | TRUE | 0.47 | 7 |
| seq-mthreaded/pals_lcr-var-start-time.3.ufo.BOUNDED-6.pals | TRUE | 0.38 | 7 | TRUE | 0.33 | 7 |
| seq-pthread/cs_stack-1 | timeout | 60.01 | 7 | timeout | 60.00 | 7 |
| seq-mthreaded/pals_opt-floodmax.5.ufo.UNBOUNDED.pals | timeout | 60.00 | 9 | timeout | 60.00 | 9 |
| seq-mthreaded/pals_opt-floodmax.5.ufo.BOUNDED-10.pals | timeout | 60.01 | 11 | timeout | 60.00 | 11 |
| seq-mthreaded/rekcba_nxt.1.M1-2 | timeout | 60.01 | 1 | timeout | 60.00 | 1 |
| seq-mthreaded/rekh_aso.1.M1-1 | TRUE | 4.92 | 1 | TRUE | 3.35 | 1 |
| seq-mthreaded/pals_opt-floodmax.4.ufo.UNBOUNDED.pals | TRUE | 19.37 | 7 | TRUE | 15.87 | 7 |
| seq-mthreaded/rekcba_nxt.3.M4 | timeout | 60.01 | 1 | timeout | 60.00 | 1 |
| seq-mthreaded/rekh_ctm.1 | TRUE | 37.03 | 1 | TRUE | 25.85 | 1 |

The trial (231 lines in the walker) admits a loop writing a pointer array
when every stored value and the entry contents come from a finite set of
known objects, checked after the iteration like the link slots. It moves
none of the five named tasks and none of the 30 sampled ones, because their
lock-state arrays receive arbitrary integer-to-pointer values, so it is not
adopted.

Follow-up issues: #1616 stays open for executing proved fixed-trip initializers exactly while keeping arbitrary pointer values and their provenance, then checking round monotonicity within each thread dispatch and round-indexed relations between thread locations and shared protocol state.
