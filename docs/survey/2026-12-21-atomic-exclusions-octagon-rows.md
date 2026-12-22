# Atomic exclusions and octagon rows

## SC

An atomic exclusion uses a foreign event's thread, guard and clock. Its
address, value and kind do not enter the formula. Reuse the exclusion for
that triple even when a symbolic address prevents byte coalescing. Each
byte still participates in read-from selection.

For a foreign event and an atomic marker the comparison matters only when
both guards hold. The guarded lifecycle prefix already used for read-from
selection can therefore settle the comparison. A begin after the event
imposes nothing. An end after the event cannot close a region before it.
An earlier end still needs its guard, and an earlier begin still needs an
enabled closing end. Once closure is certain, all older begins of that
thread are covered. A skipped join supplies no ordering.

## Octagons

Store one key per unordered pair and operation. The row records the
original direction because negating a modular difference across a wrap
can discard odd stride factors. Read the stored fact directly in that
direction and negate only on an opposite difference query. Restore the
direction before renaming. The merge still computes differences in the
result's dimension order, independent of pointer order.

All explicit rows have two live endpoints. Forgetting a dimension needs
at most two hash erases per live dimension, including itself, instead of a
scan of the potentially quadratic table. This is expected linear work.

## Measurements

Release builds with LLVM 23 against ceeb63cb2. Medians of five alternating
pairs at -m64 with --k-induction --max-k-step 4. Wall time includes the
front end and perf stat. Instructions are user-mode millions for the
process tree. Memory is Vereda's reported peak in MB. All generated
programs gave SUCCESSFUL on both builds.

| Generated case | Wall seconds | Instructions | MB |
| --- | ---: | ---: | ---: |
| 60 writes to one word | 2.230 → 1.330 | 6136 → 3560 | 183 → 97 |
| 80 concrete indices | 2.532 → 1.831 | 7012 → 4600 | 302 → 171 |
| 80 symbolic indices | 3.029 → 1.831 | 8546 → 4961 | 325 → 179 |
| 210 correlated values | 1.028 → 0.729 | 2869 → 2042 | 63 → 64 |
| 210 independent values | 0.428 → 0.432 | 1016 → 1015 | 68 → 68 |

The SC inputs expand the writes in source. Main initializes volatile
64-bit words, creates one worker and joins it. Each worker write has its
own atomic begin and end. The one-word case checks the final value. The
array cases use indices 0 through 79 in the worker. Main adds either zero
or a common nondeterministic low bit to each index in a sufficiently large
array. A separate arithmetic assertion keeps these two measurements
focused on the schedule without a final shared read.

The numeric inputs start with kinduction_octagon_two_safe. Before its
assertion each iteration defines 210 unsigned values y+i for one fresh
nondeterministic y, then assumes each differs from x. The independent
control uses a fresh nondeterministic value for each definition instead.
Reported octagon time on the correlated case fell from 0.507 to 0.217 s.
The control spent 0.001 s on both builds.

Five paired runs each of sc_sync_atomic_block_safe and its false twin
through the property wrapper, kinduction_octagon_two_safe and
kinduction_octagon_distance_false (32-bit unsigned values) kept their
expected verdicts. The small controls had noisy wall times, including
0.453 to 0.549 s on the safe atomic test with instructions down from
525 to 484 million. These are synthetic scaling results, with no claim
of more benchmark verdicts.

## Validation

A native SC test exercises two guards on one uncoalesced instruction,
including a repeated guard and both outcomes of a join. It passed on
both libraries. A local differential harness compared 115,200 row
queries after random copies, binary operations, projections, joins,
forgetting and fresh insertions in 8-, 16-, 32- and 64-bit states.
Both versions agreed on relation presence, ranges, strides and residues.
The harness inserts fresh rows only. Injecting two conflicting facts
directly in opposite directions bypasses the old comparison update,
which explicitly erased the opposite key before replacing a fact.

Follow-up issues: none
