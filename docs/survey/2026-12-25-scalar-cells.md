# Scalar cells in the reachability proof

The static unreach-call proof kept a range for each private scalar, but only
for a global that is itself an integer. The same lock kept in a structure, or
in an element of an array, had no value and the proof failed.

## Change

`analysis/cells.h` names a scalar cell by its global, its byte offset and its
integer type, and lists the loads and stores of exactly that integer.
`privateCells` follows every use of a global's address through address
arithmetic. If the address reaches anything but a simple load or store, the
global has no cells. A load at a variable offset is harmless. A store at a
variable offset, or outside the object, drops the whole global. A store that
covers some of a cell's bytes with another offset or type drops that cell.
Assembly that names the global, thread-local storage and the state of the
library models are excluded as before.

The proof now takes its scalars from these cells. A bare global is the cell at
offset 0, so its separate audit is gone. A witness still names only whole
globals: a fact about a field is left out, and the verdict does not need it.

## Measurements

The proof alone, with and without the new cells, on 3312 of the 19713
unreach-call tasks (up to 60 per directory, evenly spaced, 40 s of CPU):

| | Tasks |
| --- | ---: |
| Finished with both | 3298 |
| Have a field or element cell | 166 |
| Have one that is written | 60 |
| Proved with bare globals only | 436 |
| Proved with all cells | 437 |

No proof was lost. The new one is `68-longjmp_15-counting-global-one-method_true`.
The time of the proof did not change (382 s and 379 s in all).

Full runs with k-induction, 60 s of CPU, on 40 tasks (that one, 18 with a
written field cell, 21 proved before) gave the same verdict before and after
on each, 33 solved and 7 out of time, none wrong. Instructions stayed level on
the solved ones.

So few benchmark tasks gain. Small programs do: a lock in a structure beside a
counter updated in nested loops is proved at once, where k-induction did not
finish in 60 s. The proof also holds for a field of an array element and for a
field that is never written.

## Limits

An object whose address goes to a call, `memset` and `memcpy` included, or
through a phi or select has no cells. Interval, octagon, state closure and lock
analyses still have their own audits.

Follow-up issues: none
