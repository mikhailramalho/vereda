# Summary recurrences across inner loops

Issue #1903 (part of #1799) lists three gaps in array loop summaries. This
entry covers the first: scalar recurrences carried across an inner loop.

## Cause

SCEV builds no AddRec for an outer header phi whose back-edge value is an
inner loop's LCSSA phi, as in

```c
for (unsigned i = 0; i < n; ++i)
  for (unsigned j = 0; j < i; ++j)
    s += 3;
```

The phi stays a `SCEVUnknown`, so the walker could not give `s` a value at
an arbitrary outer iteration or after the last one, and the loop was
unrolled. #1833 removed the code that recognised these nests (count-only
outer loops, nested, quadratic and coupled accumulators); since then 35
tests were FUTURE. #1973 brought back the constant-count case through
`finalValues`, which squares the affine update, but only for pure loops
with an exact constant count above 256.

A second gate kept count-only nests unrolled: the summary required every
inner loop to have a constant bound of at most 256 even when the outer
iteration is never walked.

## Fix

`analysis/loops.cpp` now solves these phis with SCEV itself. For each
unknown header phi it evaluates the back-edge value at the loop's scope
(`getSCEVAtScope`), which completes each inner loop using that loop's
own exact count, after substituting the recurrences already found for the
inner loops (so it composes through any depth). If the result minus the
phi is invariant in the loop, or an AddRec of the loop with invariant
operands, the phi is `{start,+,step}`. Repeating until nothing changes
solves triangular systems: a phi whose step uses another solved phi gets a
higher-degree AddRec. A phi that depends on itself non-additively, or on a
value the loop loads, stays unknown and the loop is unrolled as before.
`Summary::recurrences` carries the result; the walker substitutes it into
every header and exit value it evaluates.

When an iteration has nothing to walk (no store, load, call or side exit),
inner loops are no longer walked, so they only need an exact
backedge-taken count, which also proves that they end; the bound of 256 and
the unwind limit apply only when the iteration is walked. Loads now count
as something to walk: a load's value can set an inner count without
reaching a header phi, and its pointer checks must stay.

`evaluate` handled AddRecs up to degree two. It now evaluates any degree
the way `ScalarEvolution`'s `BinomialCoefficient` does: the product
n(n-1)...(n-j+1) is formed with one extra bit per factor two of j!, those
bits are shifted out, and the result is multiplied by the inverse of j!'s
odd part modulo 2^w. The old degree-two formula is the j = 2 case.

The summaries stay exact: each value is the closed form of the same
modular arithmetic, every check in a walked iteration is still checked at
a nondet index, and a loop that has something to walk keeps every earlier
requirement.

## Results

Regression tests: 35 FUTURE tests from #1833 now pass and are CORE again
(independent, coupled, signed, narrow, wrapping and descending
accumulators, outer-varying inner counts, three-deep nests, a cubic coupled
recurrence, count-only outer loops), safe and false twins alike. The
`summary_count_accumulator` unwind runs dropped by #1838 run again. The
expected verdicts of the twins were checked natively with ASan and UBSan.
`summary_count_outer_load` caught the missing load case during development.

SV-COMP, 60 s per task, ReachSafety-Loops and ReachSafety-Arrays:

| Tasks | Main | This change |
| --- | --- | --- |
| 72 unsolved by the last nightly with a nested loop | 0 solved | 0 solved |
| 30-task sample (15 per category) | 18 correct, 12 timeouts | 18 correct, 12 timeouts |

No task changed its verdict. The nested tasks the nightly misses need loop
invariants, array contents or non-linear arithmetic, not counting nests.

## Remaining

Still FUTURE: an inner loop whose count varies with the outer iteration
and whose own value is polynomial of degree two or more
(`summary_count_cubic_{triangle,stride,narrow,descending}`). SCEV evaluates
such an inner AddRec at its symbolic count with a division, which is not a
polynomial of the outer index, so the step is rejected. The issue's other
two parts, replaying memory and lifetime effects beyond one integer cell
per iteration, and measuring the cost of deep callee nests that now reach
the trial walk, are untouched.

Follow-up issues: #2051
