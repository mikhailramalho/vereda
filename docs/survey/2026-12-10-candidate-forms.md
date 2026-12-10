# One equality, one candidate (#1338)

Recorded 2026-12-10.

`recurrences.cpp` and the difference candidates of `differences.cpp` propose
the same equality between two header phis in different written forms. For
`i = 0, j = 5` both moving by one, the differences write
`%i + -1*%j + -1*0 + 5 in [0,1)` (the starts kept as terms), the recurrences
`%i + -1*%j in [-5,-4)` (constant starts folded into the allowed value). With
a symbolic start the terms are the same but in another order
(`%i + -1*%k + -1*0 + %b` against `%i + %b + -1*%k`), and the path equalities
can write a third order. `reachableCandidates` removed duplicates by comparing
`describe()` strings, so every form reached the step, which checked and
assumed the same fact once per form.

## The change

`reachableCandidates` now compares a normal form of each candidate instead:
constant terms whose width is the sum's are folded into the allowed ranges
(the sum plus k*c lies in a range exactly when the sum lies in the range
shifted by -k*c, in wrapping arithmetic), and the terms are sorted. A
candidate with a remainder keeps its constant terms, since the remainder of a
shifted sum is not the shifted remainder. The header and the allowed ranges
stay in the key, the candidates of the inner-header lists (comparison,
relational, recurrence bounds) never pass through here, and two candidates
with the same normal form are equally evaluable by the step (a folded term is
a constant of the right width, which the step always evaluates), so only
copies of one fact are merged. The first form proposed stays, so the printed
candidates and the witness invariants keep the difference form.

## Numbers

The probe from #1239 (`gen.py F`: two loops of F counters, all starting at 0
and moving by one; `--k-induction --max-k-step 2`), three cores. Verdicts
(UNKNOWN at bound 2) and the dropped candidates are the same in every run.

| F | candidates before | after | wall before | after |
|---|---|---|---|---|
| 8  | 86   | 72   | 0.30 s | 0.30 s |
| 16 | 302  | 272  | 1.61 s | 1.55 s |
| 32 | 1118 | 1056 | 17.5 s (3 runs: 17.59, 17.47, 17.50) | 17.3 s (17.55, 17.16, 17.11) |

On main the copies are 2(F-1) of F(F-1) difference pairs, so the list shrinks
by a few percent. With #1305 (open, branch kind/1305), which keeps only the
F-1 ties per loop, every tie was proposed twice, and the change removes a
third of the list:

| F | candidates #1305 | #1305 and this | wall #1305 | #1305 and this |
|---|---|---|---|---|
| 16 | 92  | 62  | 0.34 s | 0.34 s |
| 32 | 188 | 126 | 0.82 s | 0.79 s |
| 64 | 380 | 254 | 2.45 s | 2.39 s |

The time hardly moves: the copies are equalities that hold, and checking and
assuming one twice costs the solver little. The change is a cleanup of the
list more than a speedup.

Every test whose name matches `kinduction|k-induction|candidate|interval` and
every other test with `--k-induction` in a RUN line (1078 runs) ran with both
binaries: verdicts, "Proved by k-induction at bound" lines (252 runs print
one), dropped-candidate counts and the witness invariants (22 runs write some)
are identical. 40 runs print fewer candidates (965 to 910 in all); the summed
wall time is 1402 s before and 1391 s after. Two tests time out with both
binaries (`kind_reachable_states_nested_call`, `is_pointer_invariant_list`).

## Tests

`tests/vereda/difference_one_form.c` ties three counters with constant and
symbolic starts and expects each equality printed once, in the difference
form, and the proof at bound 1 (-m32 and -m64). It agrees with a native run
under ASan and UBSan. The Vereda suite passes.

Follow-up issues: equal facts written with opposite signs are still two
candidates: for `i = 10, j = 15` both moving by -1 the differences write
`%i + -1*%j + -1*10 + 15 in [0,1)` and the recurrences `-1*%i + %j in [5,6)`.
A sign normal form (negate the terms and the ranges when the first
coefficient is negative) would merge them. Not counted in the suite; no
issue filed yet.
