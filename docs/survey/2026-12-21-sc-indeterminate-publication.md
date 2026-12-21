# Which copied pointer bytes can another access observe?

The work-stealing queues that motivated #2344 remain unresolved. This
change addresses an overapproximation in pointer admission. It does not
establish either queue's verdict.

## Diagnosing the earlier refusal

At bound four, inspection of satisfying assignments from the discarded
serial experiment on LP64 found two invalid publications. Object numbers
below belong to those runs. In both cases the queue starts with mask 1,
the workers have not stolen anything, and the resize guard in `SyncPush`
is true. The first loop writes the first `count` elements of the private
`newtasks` array. The second copies `newsize` elements to the shared
`q.elems` at line 209, including the uninitialized tail.

| Input | Push | count | newsize | Copied slot | Model interpretation |
|---|---:|---:|---:|---:|---|
| workstealqueue_mutex-1 | fourth | 2 | 4 | 3 | object 7, main's private handles |
| workstealqueue_mutex-2 | second | 1 | 4 | 1 | object 6, Stealer at a non-entry address |

Main's automatic handle array is still alive at the copy and remains
private through the joins. The code address has static lifetime and only
an exact function entry is admissible. Both temporary arrays are live
when read. The source selected no such handle or function address. The
walker decoded arbitrary bits from uninitialized bytes as those objects.
The model alone says nothing about whether a reader can ever see those
bytes. The second queue overwrites slot 1 with the pushed item after the
copy. That observation alone would not exclude an intervening reader.

## Full SC check

Keep the original value, provenance, guard and clock of every transfer.
For a direct copy from a private pointer load, track the condition under
which **every** byte was uninitialized at that dynamic load. Require the
same SSA value in the same activation. An initialized byte keeps the
ordinary publication obligation. So do pointer computations, atomic
operations and genuine volatile stores. The IR loader marks ordinary
pointer stores that it makes volatile to preserve SC events. It discards
input markers first. An absent marker on a volatile store keeps the
immediate check.

For an otherwise inadmissible copy of wholly indeterminate bytes, add a
marker bit to each written byte in the SC encoder's private ledger. The
bit is true exactly under the guarded invalid-copy condition. Initial
bytes and other writes carry zero. A read observes the marker from the
same latest enabled write as its data and provenance. A read-modify-write
observes the previous bit before replacing it. Coalescing preserves the
bits of each byte separately. Checking the disjunction of enabled reads
that see any set bit covers partial reads, partial overwrites, symbolic
aliases and every legal thread order. Only UNSAT discharges this check.
There is no schedule restriction or solver time budget.

This treats a dead copy as unobserved under Vereda's uninitialized-memory
model. It makes no claim about defined behavior in ISO C. The ordinary
uninitialized-value checks, access and lifetime checks, handle audits and
race checks remain in place. Writers can still race even when no read sees
the written value. Leak roots can observe storage outside regular SC
reads, so programs with tracked exit roots and a heap retain immediate
admission checks.

## Measurements and limits

Release builds against main `4fb2c32d0`, Clang and LLVM 23.1.6. Run each
binary on identical saved frontend IR, pin one CPU per input, and limit
address space externally to 3,500,000,000 bytes. Use the default checks
on LP64 and the SV-Benchmarks property selections on ILP32. Use
`--max-k-step 4` for the LP64 and race comparisons and the normal bound
progression for the other ILP32 checks. Apply a 90 s external measurement
limit. An expired run supplies no verdict.

| Input | Main wall s | New wall s | Main RSS KiB | New RSS KiB |
|---|---:|---:|---:|---:|
| LP64 queue 1 | 90.10 | 90.18 | 1350588 | 1579780 |
| LP64 queue 2 | 90.09 | 90.16 | 1387244 | 1482884 |
| ILP32 race queue 1 | 90.08 | 90.13 | 902356 | 906924 |
| ILP32 race queue 2 | 90.06 | 90.15 | 906476 | 911040 |
| ILP32 unreach-call queue 2 | 90.01 | 90.09 | 594140 | 602460 |
| ILP32 no-overflow queue 2 | 90.01 | 90.10 | 594896 | 603924 |
| ILP32 valid-memsafety queue 2 | 90.11 | 90.09 | 578704 | 562788 |

All four bound-four runs stopped in the first shared pointer admission
query, numbered 34 for the LP64 checks and 265 for the race checks.
The marker adds SAT work and can increase memory use. Both LP64 queues
also timed out at 300 s in a diagnostic version of this full SC encoding
before tightening the source-volatile rule. Experiments packing aligned
histories by width or selecting their values with conditional terms
instead of arrays also failed to get past admission in 90 s and 100 s
respectively. Neither change is included. Earlier time-to-UNKNOWN
measurements do not show an improvement in verification score.

The selected 1,176 concurrency tests passed, excluding the separate
native replay job. All 24 pre-existing pointer and heap-reuse controls
agreed between the two builds in paired runs. The new direct cases run
at both widths.

| Case | Main | New |
|---|---|---|
| Copy followed by overwrite before worker creation | UNKNOWN | SUCCESSFUL |
| Failing assertion after the same overwrite | UNKNOWN | FAILED |
| Another worker writes the same slot without synchronization | UNKNOWN | FAILED for a race |
| Whole pointer or single-byte read can precede overwrite | UNKNOWN | UNKNOWN |
| Initialized or partially initialized invalid pointer | UNKNOWN | UNKNOWN |
| Source volatile destination or possible heap leak roots | UNKNOWN | UNKNOWN |

The large symbolic SC unit test also checks that a marked byte is
observed precisely when either the ordinary read or the input of an
enabled RMW sees that source.

Follow-up issues: none
