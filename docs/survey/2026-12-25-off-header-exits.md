# Count completed iterations at the exiting block

## Census for #2752

Run 51737267461 had 39,201 distinct C task and property pairs. I selected
the 5,355 marked error or unknown and excluded wrong answers. I replayed
the recorded property, architecture and inputs through the wrapper on
80aa0e615 and inspected the prepared LLVM module before the walk. For 72
tasks that an earlier thread proof discharged I used IR dump mode to get
past that proof. Clang rejected pthread-atomic-qualifier/atomic-qual-cast.c.
The census covers the remaining 5,354 tasks.

I followed direct callees from the entry, skipped linked model bodies,
and examined all LoopInfo loops, counting each task once per row. Presence
in this graph does not establish that a walk reaches the loop.

| Condition on one loop in a task | Tasks |
| --- | ---: |
| At least one exit, none in the header | 1,619 |
| Above, plus preheader, unique latch and one conditional exiting block dominating the latch | 911 |
| Above, plus an exact ScalarEvolution exit count | 222 |
| Above, plus an affine recurrence in a header PHI | 156 |
| Above, with all header PHIs affine in the loop | 142 |
| No exits | 1,420 |
| No exits and an affine recurrence in a header PHI | 2 |

Of the 156, 84 were unreach-call, 47 valid-memsafety, 24 no-overflow
and one termination task. The two exitless examples were loops/sum03-2
under termination and a hardware task with non-affine state. No exitless
counting loop with only affine header PHIs appeared in unreach-call.

## Proof boundary

For a unique conditional exiting block that dominates the latch, the
exact exit count T counts back edges. The representative index covers
complete visits 0 through T−1. Run the rolled body again with header
values at T and memory after the complete visits. This last visit includes
the prefix before the exit test even when T is zero. Normal control flow
supplies the guard and incoming values for the exit PHIs. An exact count
rules out another back edge. Keep the existing frame and store checks.
The specialized header-bound fallback, abstract reductions, filters and
folds do not establish this partial-visit contract.

Pointer access checks are obligations under valid-memsafety. Admit the
corresponding instrumentation when the walker checks accesses, without
admitting unrelated arithmetic preconditions under that property.

## Results

The finite break example in #2752 changed from UNKNOWN at bound 384 to
FAILED at bound 1. The exitless example remains outside this finite rule.
Both existing header-exit examples still find the bug at bound 1.

I used the archived wrapper commands with a measurement cap of 20 CPU
seconds per process. Both openbsd_cmemset-alloca-1 and
openbsd_cmemset-alloca-2 ran out of time checking bound 4,095 on main.
With this change both proved valid-memsafety by complete unwinding at
bound 1 (1.256 and 0.025 seconds reported locally). In an intermediate
build without the access-check change neither improved.
standard_allDiff2_ground advanced from bound 2,047 to 100,001 without a
verdict. The two ntdrivers/parport.i.cil variants still timed out at
bound 1.

Follow-up issues: #2752 (exitless loops).
