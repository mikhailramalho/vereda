# One guarded accumulator for sums and counts (not adopted)

The inductive step replaced two kinds of read-only loop by their total. One
needed an unconditional `s += e` or `s -= e` and compared folds by identical
terms. The other needed the exact branch `if (a[i] == 0) count = count + 1`
from index zero, and took its total from a count the writing loop had kept.
A select, `!=`, `1 + count`, another predicate, a guarded sum or a sum of the
written values matched neither.

## What replaced them

`Loops::match` no longer looks at the update. It follows the accumulator
through the body and notes whether a branch, check, address or call can see
it. The walker then evaluates one iteration as a term: joins become choices,
and a branch that leaves the loop is taken to stay, as every completed
iteration does. The solver must show that the accumulator after an iteration
is its value before plus a step that does not depend on it. Any body of
integer operations and loads that passes is a fold, and the step is its
addend, guards included.

The ghost count kept beside memory is now a ghost sum of any term over one
element. The candidate takes that term from a later loop that reads the same
array. A store subtracts the term at the old element and adds it at the new
one, modulo the counter's width, so the sum is exact for any term. The reading
loop may use it only if the solver shows that its own step at an arbitrary
index is that term of the element there, that the memory has not changed, and
that the sum covers all its iterations.

Without a ghost sum, two folds over the same number of iterations share a
total if their steps are equal at an arbitrary index, and have opposite totals
if their steps cancel there. A total that nothing relates is arbitrary, as
before. If the body can see the accumulator, only a ghost sum will do. A
partial total is then arbitrary, except that with steps too small to wrap it
stays, with the next step, within the total.

Two facts were missing for sums of written values. The ghost sum survives a
call to a nondet function, which writes nothing. The writing loop's index is
claimed, and proved, to be at most its trip count.

A checked total is bounded by the range of its checked addend, so such a loop
may do no other arithmetic on the accumulator.

## Measurements

Of 395 tasks that reach this code, at 10 CPU seconds, main solves 184 and
this change 183, none wrongly. partial_mod_count_limited_base stays solved.
The change proves sum01_bug02 (no-overflow) in 0.2 s, which main does not.
It loses mono-crafted_9, 10 and 12, which main proves in under 0.5 s. They
need a relation between a guarded counter and the index, or its parity.
Replacing the loop by an arbitrary total drops what ordinary induction
proves. guarded_sum_parity.c shows the same loss with an array.

## Not covered

Two accumulators in one loop, folds of a loop that writes, reversed or
otherwise reordered scans, steps over two arrays, and the remaining summary
modes for writing loops.

Follow-up issues: none
