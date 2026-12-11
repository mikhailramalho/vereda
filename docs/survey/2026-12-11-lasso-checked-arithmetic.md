# Checked arithmetic for repeated-state termination proofs (#1422)

## Argument checked before implementation

SV-COMP termination asks whether every execution eventually ends (`F end`).
A FALSE answer needs one genuine infinite execution. A finite prefix ending
in signed overflow is not one: C signed arithmetic overflow is undefined
behaviour (C11 6.5 paragraph 5). Giving such a prefix an abort successor
cannot manufacture an infinite execution. For each rewritten operation,
its non-overflow successor computes exactly the original result. Thus an
infinite execution of the rewritten graph projects, instruction by
instruction, to an execution satisfying all the original no-wrap promises.
A repeated complete state and a satisfiable nonempty path back to it can be
repeated indefinitely, without overflow. All the other existing input and
walker audit restrictions still apply; this does not repair UB erased by
the source compiler, admit division/arbitrary pointer state, or widen the
existing shift rules.

Both promises must be checked when an instruction has both nsw and nuw.
Checking just signed overflow would incorrectly admit unsigned-overflow
poison, and conversely. Vector operations remain outside the audit.

Unsigned C addition, subtraction and multiplication wrap by definition
(C11 6.2.5 paragraph 9). The rewrite must not check unflagged arithmetic.
A nuw annotation is an LLVM promise, not a C unsigned-overflow rule. On
arbitrary LLVM input the argument above applies to its defined executions.
Even if a frontend overstates a promise, removing executions cannot create
a spurious infinite execution; it can lose completeness. In particular we
must not use a TRUE answer from this reduced graph to claim that a C wrap
cycle terminates.

Clang's source (clang/lib/CodeGen) was inspected.
`CGExprScalar.cpp` emits ordinary unsigned add/sub/mul without nuw. Its
explicit NUW multiplies scale VLA sizes (`sizeof` and pointer subtraction),
and its NUW+NSW subtraction in shift checking is dominated by a valid
exponent test. Other CodeGen occurrences cover array initialisation counts,
VLA allocation and dimension products, builtin count operations and target
or OpenMP lowering. These are compiler-generated sizes/bounded counts or
construct-specific promises, not a general guarantee for all unsigned C
expressions. A representable real array cannot have a byte size larger
than the address space. This is not a blanket proof for sizeof-only VLA
types or every extension. If an overstrong frontend nuw annotates a defined
wrapping execution, ending that path could hide a real cycle. It still
cannot invent a FALSE witness, and the reduced graph cannot answer TRUE.
We do not assume every language extension or
compiler-generated nuw is justified: FALSE-only use makes that unnecessary.
The unsigned wrapping regression checks the actual installed clang output
as well as the verifier result.

## Additive implementation after review

The original module stays primary, including its reachable walk, solver,
finite-loop acceleration and every walk-based TRUE proof. After a complete
original bound/proof round is inconclusive, a separate reachable checked
walk may add a FALSE answer. Only NonTermination claims are queried there.
No lasso, an unknown query or an unsupported auxiliary operation leaves
original proof state and verdict handling intact. No elapsed-time test or
time-based switch selects either proof.

Before any pass, an eligibility audit asks whether replacing only the
supported arithmetic promises could admit the whole graph. That marker
never enables a recurrent-state claim in the original graph. Ineligible
programs avoid the second load altogether. A fresh eligible load rewrites
before passes; its walker has independent terms, memory and solver state,
no induction hypotheses and no loop summaries. The existing intrinsic and
field audits also check call and declaration value attributes. LLVM 23
canonicalizes intrinsic declaration attributes on parsing, so the range
regression puts its contract on the call site, where it survives parsing.

The auxiliary graph is excluded if it has no loop of the shape #1462's
lasso check supports. A candidate is also excluded when a header phi takes
a nonzero constant checked add/sub step on its unique back edge, with the
overflow branch dominating that edge and its overflow successor ending.
Such a value is strictly ordered without wrapping on every continuing
iteration, and cannot repeat. This static no-recurrence argument only
avoids a futile lasso search; it never supplies a TRUE answer.

InstCombine may erase an abort on a proven dead overflow edge while leaving
bare unreachable. Constant branches/dead blocks are cleaned up only in
admitted checked functions: LLVM's general unreachable-block utility also
exploits assumptions and null-store UB, deliberately refused by the audit.

## Separation from #1462 and the 17 TRUE regressions

The landing base is origin/fix/1423-lasso-callee at 9ff356168451. Its frame
ownership, caller contexts, concrete-prefix handling, latch joining, nine
tests and survey are preserved verbatim. The remaining walker difference
is only admission of overflow intrinsics and extracted integer fields.
Loader/driver changes implement the checked arithmetic and independent
proof described above.

Ten former TRUE answers were blocked by selecting a reduced graph whose
completed walk was forbidden to answer TRUE. Six timeout cases also
selected that graph and lost the original finite-loop acceleration/proof.
The remaining simple-ext case never selected it, but paid an unnecessary
second load. Its original timeout was not reproduced in diagnostic replay:
main and the old change both returned TRUE at bound 31 in about 15 seconds.
Each case was replayed rather than attributing shared-machine noise to a
proof change.

All 17 now replay as TRUE within 30 seconds. Merely interleaving searches
was too expensive for Mysore-2 and cohencu7-both-t; their checked c+=1 and
n+=1/z+=6 state rules out a lasso statically. The original walk then proves
TRUE as before, at bounds 363 and 1003 respectively.

## Validation

The reset-cycle and signed global-countdown regressions test a reset that
must defeat the counter exclusion and a TRUE proof surviving an unsuccessful
auxiliary search. Native ASan/UBSan respectively runs without diagnostics
until killed and exits 0. Both requested full ctest halves pass:
2,105 and 2,104 tests, zero failures, with three and two existing skips.

The new full sweep runs main, a clean build of #1462 alone, and this change
with termination.prp, --incremental-bmc --k-induction and 30 seconds including
compilation. At most 20 binaries run at a time, comparisons use the same CPU
in 40–59, and execution order rotates. No build or ctest overlaps the sweep.
The supplied list has 2,635 program verifications plus 22 unsupported witness
validation invocations. All 2,657 entries were rerun with each binary.

| verdict | main | #1462 alone | #1462 + #1422 |
|---|---:|---:|---:|
| TRUE | 1292 | 1292 | 1292 |
| FALSE | 177 | 177 | 295 |
| UNKNOWN | 52 | 52 | 52 |
| timeout | 1114 | 1114 | 996 |
| unsupported witness validation | 22 | 22 | 22 |

There are no wrong answers and no lost main answers, task by task. #1462
alone adds zero FALSE answers on this list; #1422 adds 118 on top of it.
The initial 124 gain included six LDV cleanup-only cases: those inputs
already pass ordinary input admission, so arithmetic is not their admission
barrier. The old eager reload also cleaned their dead CFG blocks. They do
not enter the new arithmetic-only fallback; their unchanged primary walks
time out. This separate cleanup is #1498.

Follow-up issues: #1498 (the six LDV cleanup-only cases); callees with loops are #1424.
