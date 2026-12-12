# Inductive step: candidates read under another path's facts

A review of the change that learns assumed step candidates as facts
(`2026-12-11-step-affine-subst.md`) suspected that `Walk::holds()` read a
candidate under the wrong facts. It did, the bug predates that change, and it
gave wrong SUCCESSFUL verdicts for both unreach-call and no-overflow.

## The bug

`holds()` takes a header phi from the arrival's `phiValues`, but every other
operand of a candidate (an argument, a value defined before the loop, the two
values of an `ifSignedLE` guard, a global's load) went through `enc.value`, which
returns the bound term rewritten by the encoder's current facts `enc.facts`.
Those are the facts of the block walked last, not of the arrival. In `induct`,
iteration i >= 1 calls `candidates()` right after the walk of the code after
the loop, so the facts are those of the function's last block on the paths
that leave the loop. A resumed walk does the same: `advance()` restores no facts
for a loop checkpoint, so the replayed iteration reads the candidate under the
facts the previous bound's walk ended with.

The reproducer, `tests/vereda/step_candidate_foreign_facts_false.c`, keeps
x - i == n at the header, with n read once before the loop. After the loop,
`if (f == 0) return 0; if (n != 5) abort();` where f becomes 1 in the first
iteration. In the step's first iteration f is the havoc's value, so the return
block joins both paths and knows nothing of n: the check of the candidate at
iteration 1 is right. From the second iteration on f is the constant 1, the
`f == 0` path folds away, and the return block knows n == 5. The candidate
assumed at iteration 2 then read x - i == 5. The error `if (i == 5 && x != 10)`
needs n != 5, so the step proved the program at bound 2 though n = 0 reaches
the error after five iterations. An inner loop keeps the step from resuming;
without it, the resumed bound-2 walk checks the candidate at iteration 1 under
the same foreign n == 5, refutes a true candidate and drops it, which costs
precision but no verdict. The no-overflow twin
(`step_candidate_foreign_facts_overflow_false.c`) overflows at i == 5 when
x != 10.

Verdicts, -m64 and -m32 alike, before (the binary before the learning change,
and that change itself) and after the fix:

| test | before | after | native ASan+UBSan |
|---|---|---|---|
| step_candidate_foreign_facts_false | SUCCESSFUL (bound 2) | FAILED | n = 0 reaches reach_error |
| step_candidate_foreign_facts_overflow_false | SUCCESSFUL (bound 2) | FAILED | n = 0 overflows |
| step_candidate_foreign_facts_safe | SUCCESSFUL (bound 1) | SUCCESSFUL (bound 1) | only the plain abort after the loop |

Before the learning change a narrowed candidate only narrowed the arrival's
guard; with it, the narrowed equality is also learned into the arrival's facts,
so the body is walked under it too. Either way the step assumed more than it
checked.

## The fix

`holds()` now swaps the arrival's own facts into the encoder for its duration.
Every caller (`candidates()` in `induct`, `sequentialInduct`, the transition and
base-case walks) evaluates candidates per arrival, so all read them under facts
that hold on that arrival: the entry arrivals' facts, the havoc arrival's
(the entry's common facts, about values the havoc leaves alone) and each back
edge's. Facts common to all arrivals would also be sound but weaker, and each
arrival is already evaluated on its own. The resumed walk of the reproducer's
loop without the inner loop now keeps the true candidate instead of dropping
it.

## Path scoping of learned facts

`step_candidate_path_facts_safe.c` has a loop whose else path moves y to
c + 2 and checks that before it restores y == c; the step proves it at bound 1
only by applying the learned y == c, which holds for the header's values, to
y's new value. Its twin `step_candidate_path_facts_false.c` checks y != c on
that path instead, which fails once count reaches 8; it stays FAILED before and
after. The comment of `step_affine_preservation_false.c` claimed a y == c
candidate; the analysis proposes only c == count there (one path changes y by
2), so the comment now says what the test checks.

## The incremental unit test

The learning change had weakened `tests/kinduction_incremental.cpp` to accept
a walk that is no longer resumable when any candidate fails. Disabling the
learning makes the strict `walk.resumable()` pass again, and only the claims
that are one-value ranges (x == 0, x == 1) lose the checkpoint, from bound 2
on. A learned equality folds the havoc iteration to constants, so when it is
not preserved the next header's assumption folds to false, no path reaches the
bound's last iteration, and there is nothing to checkpoint. The driver drops a
failing candidate and starts a fresh step anyway. The assertion now allows a
non-resumable walk only when a failing claim is such an equality, and a comment
there says why.

Follow-up issues: #1575 (audit what else reads the encoder's facts when a loop
checkpoint resumes; `advance()` restores them only for a call checkpoint, and
this change covers `holds()` alone).
