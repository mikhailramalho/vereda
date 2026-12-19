# Short-circuit atomic polling in threaded safety checks

The timeout sample in #2200 included loops such as Peterson's
`while (atomic_load(&flag) && atomic_load(&turn) == 1) {}`. Either
load can lead to an exit. Requiring only the header to exit made
the walker replicate both reads for each retry in every outer round.

For a threaded poll with only system-scope sequentially consistent
loads from initialized integer globals and the existing no-trace
instruction and register checks, delete the unsuccessful traversals
from an SC execution. They write nothing, leave no changed header
registers and cannot supply a value to another thread. Every other
step can stay in order, including steps between the reads of the
last test. The walker keeps that whole test with its load checks and
each possible exit. The retained schedule is itself a possible first
test. A blocked thread need never exit. This reasoning applies to
safety and leaves deadlock checking, synchronization, CAS and loops
with changed header registers under their existing rules.

## Paired runs

I used Release builds of main `2b5fe209` and this change, with
SV-Benchmarks `eb5dbd4c` under `c/pthread-protocols`. I ran each
input with `vereda.py -m32 --property-file ../properties/no-data-race.prp
--unwind 7` and a 35 s wall limit. For counts, I separately added
`--dump-smt-only`, logged `ledger.events.size()` before copying
the ledger in `src/concurrency/sc.cpp`, and counted declarations
matching `declare-const sc_source_` in the dump. Each pair shows
main followed by the change.

| Task | Raw events | Source selectors | Solver run including front end |
| --- | --- | --- | --- |
| mutex-peterson | 1786 → 778 | 224 → 56 | timeout → timeout |
| mutex-peterson-swapped-entry | 1576 → 568 | 210 → 42 | FALSE_DATARACE (9.0 s) → FALSE_DATARACE (0.6 s) |
| event-stop-ack | 413 → 341 | 44 → 32 | UNKNOWN → UNKNOWN |
| event-pause-resume | 1079 → 575 | 84 → 42 | timeout → timeout |
| token-round-robin | 1338 → 330 | 98 → 14 | timeout → UNKNOWN (1.5 s) |

At bound 3, Peterson went from 482 to 338 events and a timeout to
UNKNOWN in 4.6 s. Both versions found the swapped-entry race at
bound 3. Wall times are single observations with concurrent jobs.
The remaining bounded outer loops still prevent a proof. These
measurements show the reduction in generated work, with no claim
of resolving the entire nightly timeout population.
