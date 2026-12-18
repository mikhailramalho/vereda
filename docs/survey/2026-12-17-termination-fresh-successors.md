# Fresh allocation successors in termination proofs (#2047)

A conditional whole-slot assignment can introduce arbitrarily many
generations from the same allocation site. Keep the possible origins,
including merged returns, and writes through each site in the cached IR
inventory. At each cut, match slot writers again and check every possible
link displacement against each origin. Require a constant nonoverflowing
calloc extent, untouched contents and no release or lifetime effect that
could invalidate the read. One bad origin defeats the certificate.

Allocation failure goes to null immediately. Success adds one step
through a live object whose link bytes are all zero. Contract that step
only for detecting cycles. The remaining iteration still has to cover
execution with a non-null fresh pointer. Introduce independent arbitrary
pointers after header havoc has installed the historical tags. This
deliberately loses precision in replay and avoids picking one concrete
generation for the proof.

## Checks

Compared with f75b33525 at unwind two, the guarded allocation and a
nonzero field offset with two allocation sites changed from UNKNOWN to
TRUE at both widths. A short allocation, malloc, a mixed allocator
wrapper, a write creating a cycle, a release and a possible cycle among
globals stayed UNKNOWN. The two existing forward and disjoint store
cases stayed TRUE.

At ILP32 and unwind three all ten ntdrivers-simplified inputs stayed TRUE
and all nineteen termination-memory-linkedlists inputs stayed UNKNOWN.
Across three runs alternating binary order by input and repetition,
median total CPU seconds including the front end went from 3.57 to 3.58
for the twenty focused runs, 2.71 to 2.82 for drivers and 3.99 to 3.94
for linked lists. These short runs do not establish a speed change.

Follow-up issues: none
