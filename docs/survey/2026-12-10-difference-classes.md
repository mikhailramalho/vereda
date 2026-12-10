# Difference candidates by class (#1305)

Recorded 2026-12-10.

The k-induction candidates include, from `analysis/differences.cpp`, one
equality `a - b == a0 - b0` for each pair of same-width header phis whose
difference SCEV finds preserved by the back edges (a0, b0 their values from
the preheader). With n counters that move together that is n(n-1)/2
candidates, all of which hold, and the step checks and assumes every one at
each solve. The probe from #1239 (`gen.py F`: two sequential loops of F
counters, each incremented behind a `__VERIFIER_assert` that does not stop;
`--k-induction --max-k-step 2`) spent at F = 32 about 14 of its 17.4 s in
three solves of a step that holds, with 496 such equalities per loop.
The other producers do not make pairs: `recurrences.cpp` ties each affine
phi to the first of its width, and `path_equalities.cpp` proposes at most
four per loop.

## The change

When both phis of a pair add the same constant c on every path through the
loop (`constantStep`, built on the walk the remainder candidates already
use: adds and subs of constants, merges and selects; any other update gives
no step), the pair is not proposed; instead the two are joined into a class,
and each class proposes only the equalities that tie each member to its
first phi. A phi whose preheader value the step cannot evaluate (an undef
start) stays out of the classes, so its pairs are proposed as before and
ignored by the step as before.

## Why the result is the same

The step keeps the largest subset G of the list whose members' checks all
fail to be satisfiable when G is assumed (Houdini; see
2026-12-09-batch-candidate-drop.md on #1239). For a pair in a class, the
entry obligation holds trivially (the phis equal their preheader values on
the one entry edge), and the step obligation holds whatever else is
assumed: after one iteration a' - b' = (a + c) - (b + c) = a - b, so the
pair's own assumption at the havoc gives the claim. Such a candidate is
never refuted, in any round, so the old list's G contains every class pair,
and the new list's G contains every tie. Over the header values, the class
pairs proposed before and the ties proposed now are equivalent conjunctions:
both say that x - x0 is the same for every member x of a connected class (a
class is a connected component of the proposed pairs, so the ties imply no
pair the old pairs did not). So in every round both lists assume the same
facts, refute the same other candidates, and end with equivalent G; the
proofs, bounds and dropped candidates are the same. Pairs whose phis do
not have one constant step (conditional updates such as
`difference_symbolic_safe.c`, or steps through another phi) can be refuted
under some assumptions, and grouping them could lose a pair the old list
kept, so they are proposed pairwise as before.

## Numbers

The probe, before and after, on the same three cores. The verdict is
UNKNOWN at bound 2 in every run, and the dropped candidates are the same
lines in the same order (2F of them).

| F | wall before | after | longest step solves before | after | peak before | after |
|---|---|---|---|---|---|---|
| 8  | 0.31 s  | 0.21 s | 0.03 s | 0.006 s | 45 MB  | 45 MB |
| 16 | 1.62 s  | 0.34 s | 0.39 s, 0.35 s | 0.016 s, 0.012 s | 54 MB  | 46 MB |
| 32 | 17.40 s | 0.81 s | 5.7 s, 5.5 s, 2.7 s | 0.05 s, 0.04 s, 0.02 s | 100 MB | 49 MB |

Every test whose name matches `kinduction|k-induction|candidate|interval`
(859 runs) and every other test with `--k-induction` in a RUN line (193
runs) ran with both binaries: verdicts, "Proved by k-induction at bound"
lines (235 runs print one) and dropped-candidate counts are identical, and
the summed wall time is unchanged (824 s and 825 s on the first set). An
instrumented build showed that among these only the new tests form a class
of three or more phis; the others have no class or classes of two, where
nothing changes. So the suite shows the change is safe, not that it is
used; the probe and the new test are where it is.

## Tests

`tests/vereda/difference_classes_safe.c` ties counters with constant and
symbolic starts and asserts relations between members other than the first
(proved at bound 1, -m32 and -m64; 7.1 s before, 1.9 s after);
`difference_classes_false.c` asserts one relation off by one and fails.
Both agree with native runs under ASan and UBSan.

Follow-up issues: none filed. Two gaps remain. Phis updated together but
not by one constant (the same conditional increment on n counters) still
give n(n-1)/2 pairs; grouping them exactly needs a test that a pair cannot
be refuted, such as matching their updates path by path. And a tie that
`recurrences.cpp` also proposes (each affine phi against the first of its
width, constant starts folded to the right) is the same claim as the
difference tie with the starts as terms, but `reachableCandidates` compares
`describe()` strings, so the step checks both.
