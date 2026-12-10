# Dropping every candidate one step model refutes (#1239)

The inductive step dropped one refuted loop-header candidate, threw its
solver away and walked the step again; with several loops the round then
started again at the first loop. F refuted candidates cost F walks and F
solvers, each solving again every check before the failing one.

The step now reads, in the model of the first failing candidate check, the
check of every other candidate, and drops all that are true in it before the
one rebuild. Nothing extra is solved.

## Why the result is the same

A candidate has one check, the disjunction of its entry obligation (the
arrivals from outside the loop, before any candidate is assumed) and its
step obligation (the header after one assumed iteration, where every
candidate of the list was assumed at the havoc). The second depends on the
other candidates: this is Houdini, and the step keeps the largest subset G
of the list in which every member's check is unsatisfiable when G is
assumed.

Three facts carry the argument.

1. Hypotheses only strengthen arrival guards, so a model of the step under
   a list S, restricted to what a smaller list S' assumes, is a model under
   S'. A check satisfiable under S stays satisfiable under every subset.
2. A check that is true in a model of the solver's constraints is
   satisfiable under the current list. So each candidate dropped here is
   refuted under the current list, exactly as the first one is.
3. No member of G is ever refuted while the list contains G: a model would,
   by 1, refute it under G itself. So any order of dropping refuted
   candidates, one or many at a time, keeps the list a superset of G.

The step holds only when every check is unsatisfiable, candidate checks
included. A list that contains G and passes all its own checks is G. So a
proof at a bound is found with the list equal to G in either scheme, and
the exported invariants are the same. When a property fails first and the
step gives up at this bound, the two schemes may leave different lists,
both supersets of G; by 1 the property fails under G too, so neither would
have proved this bound, and at the next bound both descend to that bound's
G before anything else can happen. (With inner loops the unrolled paths
grow with the bound, so a candidate refuted at one bound is refuted at
every later one; without them the checks do not depend on the bound.)

With several loops, a step evaluates only candidates at its own header and
at the loops before it, and a loop after the step's loop is not walked, so
the same argument runs loop by loop; the driver's restart already copies
the whole list, however many were dropped.

## Where it does not hold, and is not done

Once the step replaces an inner loop by its transition (`abstractInner`),
the walk changes with each retry: a later refinement assumes checked
hypotheses at the inner header, and a candidate that the unrefined
transition refutes can hold under the refined one. Fact 1 then no longer
orders the walks, and when a candidate is dropped decides whether it
survives. One at a time, a property check that fails before the second
candidate's check moves on to the refinement with that candidate kept;
dropping it early would lose it. So the batch applies only while
`abstractInner` is empty; after that the step drops one candidate per walk
as before, and the inner-bound candidates are untouched. The first
replacement needs every property and candidate check to hold (the solver
reaches unwinding checks last), which by the above happens at G in both
schemes, so the refinements start from the same list.

A solver that answers unknown is outside the argument, as it was before.

## Numbers

Probe p: two sequential loops, each with F counters incremented together
behind a `__VERIFIER_assert` that does not stop, so each gets a wrong
[0,4) range; `--k-induction --max-k-step 2`. The equality candidates tie
the counters, so one model refutes every range of the loop. Probe q: the
same, each counter under its own nondet branch, so nothing ties them.
Dropped candidates are 2F in every run and the dropped sets are equal
before and after; the verdict is UNKNOWN (bound 2) in all.

| probe | F | step walks before | after | time before | after |
|---|---|---|---|---|---|
| p | 8  | 21 | 7 | 0.36 s | 0.27 s |
| p | 16 | 37 | 7 | 1.75 s | 1.22 s |
| p | 32 | 69 | 7 | 18.7 s | 15.5 s |
| q | 8  | 21 | 21 | 0.49 s | 0.50 s |
| q | 16 | 37 | 37 | 0.82 s | 0.85 s |
| q | 32 | 69 | 69 | 1.78 s | 1.82 s |

Before, walks are 2F + 5; after, 7 on p whatever F is. On q the model that
refutes one range leaves the others at values that satisfy theirs, so
nothing more is dropped: the change helps only candidates one model
refutes together. Peak memory is unchanged (95 MB at p, F = 32). The
machine was loaded: repeated runs of p at F = 32 gave 18.7 to 24.9 s
before and 15.2 to 26.4 s after, the spread being in the three long
solves, so only the walk counts are firm.

The walks were never the main cost of p: at F = 32, 15 of the 18.7 s are
three solves of a step that holds, about 500 pairwise equality candidates
each (5.9 s, 6.1 s and 2.8 s), and the first loop's step is solved twice
because a drop at the second loop's header restarts the round.

## Not adopted: solving every candidate check after the first failure

Asking the solver for all candidate checks (`decide` with `all`) once one
fails drops the independent ones too: q at F = 32 goes from 1.78 s to
0.71 s and 69 walks to 7. But the disjunction over the hundreds of
candidates that hold is far dearer than their separate queries: p at
F = 16 goes from 1.75 s to 2.95 s and at F = 32 from 18.7 s to 35.2 s. The
same argument makes it exact, so it can return once the cost of the
holding candidates is dealt with.

Follow-up issues: (1) independent refuted candidates still cost one step
walk each; solve the remaining candidate checks after the first failure
without the joined disjunction. (2) The producers propose an
equality candidate per pair of header phis (about 500 for 32 counters) and
the holding step spends 6 s on them. (3) A drop at loop j's header resets and
solves again the steps of the loops before j, which never evaluate that
candidate.
