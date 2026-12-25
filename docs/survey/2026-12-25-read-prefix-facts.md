# Array facts a loop learns by reading

After `for (...) if (a[i] > m) m = a[i];` every element before `i` is at most
`m`. The step proposed such facts only for the elements a loop writes, so a
later loop that asserts `a[x] <= m` was never proved at a large bound
(part of #1736).

## Change

The producer takes each integer comparison that a later assertion or error
call forces, and proposes it at the header of an earlier loop that reads the
same elements. ScalarEvolution gives both addresses. The earlier load must be
an affine recurrence of its loop. The later address must be the same start,
some whole strides apart, plus the stride times an iteration number of its own
loop, or times one value such as an index `x`. So `a[i]`, `a[i + 1]`,
`a[i - 1]`, `*p++`, a struct field and a row of a matrix all follow from one
rule. An unwrapped recurrence under an extension that SCEV kept from before it
knew this is extended term by term.

The claim covers the elements from the later code's first one up to the one
the earlier loop reads next. A symbol counts the loop's iterations: zero at
entry, one more on each back edge, at most the trip count. The claim says that
every affine phi of the loop has the value SCEV gives it after so many
iterations, and this is checked like the rest. The consumer's own instructions
give the comparison, with the phis of its loop taken from their recurrences.
Values the earlier loop leaves behind are read at its header. Branches on the
way to the comparison become guards of the claim.

The step assumes the claim by changing the array: an element that breaks it
is replaced by the other operand, or by its neighbour for `<`, `>` and `!=`.
An array that satisfies the claim is left as it is, so no state is lost. The
entry and back-edge checks use one arbitrary element. A claim that either
refutes is dropped.

The replacement needs the claim at every index, which it gets by
substitution. Substitution does not enter floating-point terms, so the step
evaluates the claim at two indices and uses it only if substitution turns one
into the other.

`Terms::substitute` recorded terms as free of a symbol when it replaced that
symbol by itself. Later substitutions then left the symbol in place. It now
returns at once in that case.

A claim that is false changes elements that a true written-prefix claim
describes, and both were then refuted. The step now states the written claim
again for the element its check uses. Where the written claim gives each
element an exact value, that value already decides a claim about nothing else
the loop changes, so such a claim is not tried. A sum kept beside memory is
tied to the array as it is when the sum is recorded, so the array takes the
claims first.

## Covered

Any integer comparison, elements of 8 to 64 bits, widened or not, a stride of
at least the element size, and a consumer that is a loop or a single read. The
earlier loop must be outermost, without inner loops.

Not covered: loops that count down, since the step writes the claim into the
array as one run that ascends from a fixed start; nested loops
(`array-multidimensional/max-2-u`); floating-point elements; and elements
inside arithmetic (`a[i] % 2 == 0`). A later loop that walks a pointer gets the
claim, but its own step does not relate the pointer to the end of the array, so
the program stays unproved.

Two claims about one element can conflict: after `a[i] == c[i]`, making
`a[i] == b[i]` true changes `a[i]` again. An earlier version chose the side
that no other claim compares. That was a preference, not a rule, and is gone.
It cost `standard_compareModified_ground` and `read_prefix_copy`, now a known
bug.

## Measurement

60 s of CPU time per task. Of the 95 unsolved safe ReachSafety-Arrays tasks,
10 are now proved. Main with general array sums (#2736) proves none of them.

| Task | Time (s) |
|---|---|
| `flag_loopdep_simple` | 0.5 |
| `sanfoundry_02_ground` | 1.9 |
| `sanfoundry_27_ground` | 0.5 |
| `standard_compare_ground` | 0.8 |
| `standard_find_ground-1` | 0.3 |
| `standard_maxInArray_ground` | 0.7 |
| `standard_minInArray_ground-2` | 0.5 |
| `standard_password_ground` | 0.8 |
| `standard_strcmp_ground` | 0.3 |
| `standard_vararg_ground` | 0.3 |

A random sample of 40 solved ReachSafety-Arrays and ReachSafety-Loops tasks
kept every verdict, at 119 s against 118 s.

`kinduction_finite_scan` checked that the step gives way to a finite base. The
step now proves that program at bound 1, so the test scans downward, which the
claim does not cover, and `read_prefix_scan` keeps the old program.

Follow-up issues: none
