# Termination: loops bounded by the object they walk

Most termination tasks that expect TRUE and stay UNKNOWN stop at a loop in
the program's own code, and about 90 of those loops are hand-written string
functions (cstrlen, cstrcpy, cstrcmp, cstrspn, ...) that stop at a
terminator byte. SCEV cannot count such a loop: its exit depends on memory.

The termination proof now also accepts a loop when every iteration that goes
on loads or stores at an address SCEV sees as an affine recurrence of that
loop with a nonzero constant step. The access then leaves its object after
finitely many iterations, and going on would be an out-of-bounds access. The
proof assumes the program has no undefined behaviour, as decided for
termination on 2026-12-05; sv-benchmarks' termination.md does not settle it.
The access must be in a block that dominates every latch, so a conditional
access does not count, and the recurrence must belong to the loop itself.

Pointer increments and 64-bit indices qualify. A 32-bit index on a 64-bit
target does not: the analysis strips no-wrap flags, so SCEV cannot fold the
extension of the index into the recurrence. Linked structures, counters kept
in memory at a fixed address and accesses only on some iterations stay
unbounded.

## Measurement

Every termination task ran with main (3d65500d) and this branch, `--unwind 1`
so only the proof can answer TRUE, 60 s and 4 GB each:

| main | branch | tasks |
|---|---|---|
| UNKNOWN | UNKNOWN | 1,687 |
| TRUE | TRUE | 838 |
| UNKNOWN | TRUE | 104 |
| timeout | timeout | 4 |
| error | error | 1 |

All 104 gains expect TRUE (termination-15 30, array-memsafety 21,
termination-memory-alloca 20, termination-dietlibc 16,
termination-crafted-lit 6, loops 5, others 6). No task expected FALSE became
TRUE.

Follow-up issues: #965, #966.
