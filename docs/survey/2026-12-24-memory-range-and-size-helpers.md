# One definition for range writes and access sizes

An audit listed four places where two paths of the memory model do the same
work in different ways. Each was read, and tested for a wrong verdict. None of
the four differences gives one.

## What was found

**Joins and the mark on the lifetime array.** A join of two states merges
`trackedDead`; a join of several does not compare it. That is right. The mark
says that every write to the array `dead` was accounted for. It is a fact about
the array, not the path, so states with the same array share it. A comment now
says so.

**Three range writes.** A fill or havoc of constant length, a copy of constant
length and a write of symbolic length each spelled out the same definition: the
new value inside the range, the old element outside. They now build it from one
helper. The differences listed between them are not faults:

- A symbolic havoc passes no test for the indices it misses, because the term
  builder derives the same test from the range.
- A symbolic copy into an array of elements passes none either. That only
  costs a reduction, and none of 636 programs with fills or copies built such
  a read.
- A copy does not pass on its flag for backing arrays when the destination is a
  choice. The flag is set only for a constant destination.

**Bases and sizes.** The lookup of an object's base handles a choice of two
constants by recursion, which stops after one step. Using the walk over nested
choices that sizes use gave no gain and is not adopted.

**Two bounds checks.** The check that a pointer is readable compared the offset
with the size of each object in turn. The check for a violation looks the size
up once. Both now use the lookup. Dropping the objects too small for the access
would be wrong for a violation: those are the ones it must report.

## Measurements

| Comparison with main | Programs | Result |
| --- | ---: | --- |
| Formulas, range writes | 633 | identical |
| Formulas, bounds checks | 206 | 203 identical; the 3 new tests differ |
| Formulas, both, up to bound 3 on benchmark tasks | 91 | identical |
| Random range writes, joins and frees, against native runs | 500 | same verdicts |
| Random `__VERIFIER_is_allocated` queries, against a model | 500 | all right |

The random programs run at 32 and 64 bits, and those that check contents or a
query come as a safe and a false twin. Before the change, main was also right
on another 700 random programs.

The walk for bases took 2545 s against 2548 s in total on 320 solved tasks.
With the two helpers the same 320 tasks give the same verdicts, in 3033 s against
3013 s; single tasks moved both ways, as their formulas are the same.

One of the 500 programs gives a wrong `VERIFICATION SUCCESSFUL`, before and
after: it reads a local after its block ended and does not use the value. That
is the fault of issue #2633, outside the memory model.

Follow-up issues: none
