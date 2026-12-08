# Loop-header candidates for the inductive step (#35)

The inductive step (`Walk::induct`) havocs the loop's header and then
assumes k iterations, so it fails wherever the havoc admits states no run
reaches: loop-invariants/const.c needs s == 0, which no bound shows. The
step now takes candidate invariants of the loop header from any producer,
checks them, and assumes those that pass.

## Candidates

`analysis/candidates.h` is the only interface. A candidate names a loop
header and claims that a wrapping linear sum over values lies in one of a
few ranges: a range of one phi, a finite set of values (several single
ranges), or an affine equality (one value). A value is a phi of the
header, an integer global (the cell's contents at the header), or a value
the loop does not change (a constant, an argument, an instruction in a
block that strictly dominates the header). The step skips a candidate it
cannot evaluate. Two producers exist:

- `analysis/intervals.h`: an abstract interpretation of the entry function
  over `llvm::ConstantRange`, the wrapped intervals LLVM uses for its own
  range analyses. Branch conditions (icmp, and/or/not of them, switch
  cases) and the conditions of `__VERIFIER_assume` and `__VERIFIER_assert`
  narrow the ranges on their paths, and an infeasible edge is dropped.
  At headers the ascent widens to the next threshold (each compared
  constant and its neighbours) or to the signed extreme; two descending
  passes then narrow. Arithmetic is `ConstantRange::binaryOp` and
  `castOp`, which wrap; ir has stripped nsw and nuw
  (2026-11-27-termination-scev.md), and nothing here assumes their
  absence. Each header phi with a range neither full nor empty is a
  candidate.
- `analysis/recurrences.h`: SCEV's affine add-recurrences of a header.
  With x = {a,+,s} and y = {c,+,t}, t*x - s*y equals t*a - s*c at every
  visit, exactly modulo 2^w whatever the iteration. Each recurrence is
  related to the header's first one of its width; symbolic starts become
  terms. It is the second producer the interface was asked to support,
  and about 60 lines.

Later producers (values from the explicit-state search, points-to facts)
only need to build `Candidate`s.

## Crab or ConstantRange

Plan §6 names Crab (with PPLite) for invariants. Crab itself is a C++
library, but it brings Boost, GMP and a domain library (PPLite or APRON for
polyhedra), and it reads its own CFG language, which needs a translation
from LLVM IR (clam, whose LLVM support trails the releases; Vereda builds on
LLVM 23 only). That is a large dependency and a second IR to keep faithful
to the walker's wrapping semantics. Crab's intervals give nothing over ConstantRange on the targets (const.c,
conflict_branch4); what they need is narrowing through branch conditions,
which takes about 330 lines here. Crab's real gain is relational domains
(octagons, polyhedra): eq1.c needs w - x == 0 where both change on the same
branch, which neither intervals nor SCEV express. ConstantRange was chosen;
a relational producer is a follow-up, and because every candidate is
checked, it can be a small special-purpose one or Crab later.

## Soundness

A candidate is an assertion at the top of the loop header, not a fact. The
step checks it twice and assumes it everywhere else:

- (A) on the arrivals from the entry, before the havoc: the first visit of
  the header;
- (C) at the first header after the havoc, one assumed iteration later,
  where the havocked header satisfies every candidate and that iteration
  satisfies every property check (the hypotheses of the existing step);
- assumed: on the havocked header and every header after it, the checked
  iteration's included.

Each check takes the arrivals' guards before any candidate is assumed
there. The step holds only if every check, the candidates' included, is
unsatisfiable.

Claim: if (A), (C), the base case to bound k and the step's other checks
hold, then every reachable header satisfies every candidate and no
property fails. Take the iteration m at which a run first violates
something, counting a candidate failing at header m as a violation of
iteration m. If a candidate fails at header m: m > 1 by (A), and header
m-1 and iteration m-1 violate nothing, so (C) says header m satisfies it.
If a property fails in iteration m ≤ k, the base case finds it. If it
fails in iteration m > k, iterations m-k..m-1 violate nothing, so they
satisfy the step's hypotheses and the candidates, header m satisfies the
candidates, and the step's checked iteration finds it. Assuming a
candidate at the checked iteration's header is the assert-then-assume of
any assertion: a run on which it fails there is caught by (C) at an
earlier header.

The brief asked for the candidates to be checked at every header the base
case visits and in the step's checked iteration (k-inductiveness). Checking
(A) and (C) is 1-inductiveness relative to all candidates and the
properties, which is what a post-fixpoint of an abstract interpretation
satisfies by construction; it needs no change to the base case, whose
verdict machinery would otherwise have to tell candidate checks from
properties, and the checks do not depend on k.

A candidate whose check is satisfiable is dropped, and the step is walked
again at the same bound without it (Houdini). Each round drops one, so
there are at most as many rounds as candidates, and which are dropped
depends only on satisfiability, never on time or counts. A check that
fails because another candidate was wrong is dropped too; that costs
precision, not soundness. A property violation before any candidate's
check stops the rounds: fewer hypotheses would not remove it. (A) and (C)
do not depend on the bound (the step's loop is the entry function's only
one and its callees are loop-free), so the drops happen at the first bound
the step runs and the resumed step keeps the rest; `Incremental`'s
checkpoint precedes the hook, so a resumed step adds the same terms as a
fresh one (`tests/kinduction_incremental.cpp`).

So a wrong candidate, from a bug in a producer or a producer that guesses,
costs a round, never a wrong TRUE. The tests make this concrete with a
program that defines `__VERIFIER_assert` without stopping the run, so the
interval analysis's narrowing after it is wrong: interval_step_drop_false.c
(wrong at (C)) and interval_entry_drop_false.c (wrong at (A)) give FAILED,
and with either check removed from the walker they gave SUCCESSFUL.

## Tests

`tests/invariant_candidates.cpp` checks both producers on IR (a flag that
stays 0, a counter with a threshold and narrowing, an unbounded i8 counter
that gets no interval, an assumed bound carried into the loop, constant and
symbolic recurrence starts). `tests/kinduction_incremental.cpp` now also
runs with candidates on the phi and on the global: the resumed step equals
the fresh one at bounds 1, 2, 4 and 7, and each candidate's check is
satisfiable exactly when it is wrong at (A) or (C). The C pairs in
`tests/vereda/` (`interval_*`, `recurrence_*`, -m32 and -m64) need a
candidate to be proved, or are false programs that a wrong candidate
(no wrap, a trusted narrowing) would make SUCCESSFUL. They also ran
natively under ASan and UBSan without a report.

## Measurements

Verdicts only (timing is for the perf box): the 86 ILP32 loop-invariants
and loops tasks of 2026-12-07-incremental-induction.md, `-m32 --property
unreach-call --k-induction --max-k-step 384`, 60 s, main (4579a614) and
this branch side by side. 73 of them list unreach-call with a verdict.

| | TRUE | FALSE | UNKNOWN | timeout | correct | wrong |
|---|---|---|---|---|---|---|
| main | 33 | 33 | 12 | 8 | 57 | 0 |
| branch | 37 | 33 | 8 | 8 | 61 | 0 |

The four gained are loop-invariants/const and eq2, loops/n.c11 and
loops/sum01-2, each proved TRUE; no verdict got worse and no candidate was
dropped on these tasks. eq1.c stays UNKNOWN (it needs w - x == 0, #1096).
infeasible-control-flow/conflict_branch4, inconclusive on main up to the
bounds tried, is proved at k = 1 (the threshold widening keeps c in
[0,200000], so st and a stay 0). Three imported ESBMC tests become CORE:
esbmc-k-induction/github_1092_1_true, github_1092_4_true (a status flag in
[0,3)) and sum01 (2*i - sn constant, the recurrence producer). Both
producers together take well under a second on the perf-tracker IR
(32_floppy.c.ll, 27_exStbFb.c.ll).

Two tests in tests/vereda changed: kinduction_two_safe.c and
kinduction_resume_safe.c test that the step resumes to bound 2 or 3, but
their states {0,1} now fit an interval that proves them at k = 1, so their
machines alternate 0 and 5, whose interval still admits the states the
step must rule out by induction.

Follow-up issues: #1096 (relational candidates, eq1.c), #1097 (scalar cells in
the interval producer), #1098 (candidates for the loops #1077 adds).
