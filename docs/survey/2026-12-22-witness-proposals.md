# Share recurrence proposals during invariant export

A correctness witness may need additional congruences for several loop
headers in one function. Regenerating every recurrence once per header
multiplied work even when the driver kept only modular candidates.
One replay pass now groups the modular recurrences by header in producer
order. Each request filters them by its own available values. The driver
still checks each replay independently. When it already has proof candidates,
it skips constructing the non-modular comparisons, ranges and differences
it would discard.

When projecting checked facts through LCSSA copies, a completed PHI has
already contributed every incoming edge. Reusing it avoids visiting every
path in a reconverging graph. An active PHI still rejects a cyclic chain.
The dominance and loop caches last only for their read-only passes.

A direct Release probe on CPU 30 compared 76baac707 with this change over
five pairs. One function had 150 sequential self-loops, each with an i32 PHI
starting at zero, incrementing by two, and a low-bit test. Requesting modular
proposals for every header took a median 197.2 ms before and 1.89 ms after.
All 300 rows of header names, moduli and allowed ranges matched in order.
These timings cover the proposal stage only. The kinduction_unreach_safe
witness content matched at both widths after excluding UUIDs and timestamps.
The carried projection test covers the shared copy, bypass, cyclic copy,
and the order of the modular subset on repeated queries.

Follow-up issues: none.
