# Incremental inductive step (#34, second step)

#1044 rebuilt the inductive step's solver and walk from scratch at every
bound, so tasks it could not prove spent their time re-walking:
loop-invariants/const.c timed out at 60 s where main gives UNKNOWN in 1 s.

The driver now keeps one `BMCState` and `walker::Incremental` for the step.
`Walk::induct` takes an ordinary checkpoint just before the checked
iteration. At the next bound the existing rollback restores the havocked
header, the k hypotheses, checks, bindings, fresh-input numbering, memory
and trace; the formerly checked iteration is replayed as a hypothesis, and
only the new iterations are walked. That is the same formula a fresh step
at the new bound builds: hypotheses on back edges, checks on exit paths,
unwinding never assumed. Solver queries use assumptions, so the old checked
iteration leaves nothing asserted. If the checked suffix asserts a global
constraint, the existing constraints-epoch guard drops the checkpoint and
the step is rebuilt. A step that turns out unsupported is not retried at
later bounds.

`tests/kinduction_incremental.cpp` checks, with an UNSAT query per check,
that the resumed and fresh formulas are equivalent at bounds 1, 2, 4 and 7
for safe and false machines, nondeterministic exits and a global write.
`kinduction_resume_{safe,false}.c` resume from k = 1 to k = 3 at `-m32` and
`-m64`; the C examples also ran under ASan and UBSan (64-bit).

On the 86 ILP32 loop-invariants and loops tasks (60 s, `--max-k-step 384`,
two runs per binary in opposite orders), verdicts match #1044 (33 TRUE, 33
FALSE) and CPU drops from 836 s to 623 s (main without induction: 697 s).
const, eq1 and n.c11 now end UNKNOWN in 7–20 s instead of timing out. The
retained solver raises peak memory on such tasks (eq1: 120 to 245 MiB).

Remaining: invariant strengthening (#35, #36), loops other than one
unnested entry loop, and reuse when a suffix asserts a global constraint.

Follow-up issues: #1077 (other loop shapes), #1078 (resuming after a global
constraint).
