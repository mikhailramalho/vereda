# Read unchanged bytes through shared memory joins (#1430)

Recorded 2026-12-11. Starting commit ca0e8d0f, the pointer-offset fold from
unmerged PR #1458. PR #1474 is absent. All commands and children ran on CPUs
60–79, following this task's explicit affinity instruction. No network,
commits, pushes, or GitHub operations were used.

## Reproduction and the six tasks

The starting binary is this branch's base, origin/fix/1428-choice-offset-fold
(PR #1458), built before any change.

The exact task names, relative to sv-benchmarks' `c` directory, are:

| Task | Starting wall seconds | Final wall seconds | Starting bottleneck |
| --- | ---: | ---: | --- |
| hardness/hardness_wrappers_wrapper_sp_file-131.yml | 2.021 | 0.633 | Already proves; division abstraction discharges step |
| hardness/hardness_wrappers_wrapper_sp_file-135.yml | timeout | 0.991 | k = 1 step |
| hardness/hardness_wrappers_wrapper_sp_file-176.yml | 1.102 | 0.315 | Already proves; division abstraction discharges step |
| hardness/hardness_wrappers_wrapper_sp_file-31.yml | 1.886 | 1.082 | Already proves; exact step |
| hardness/hardness_wrappers_wrapper_sp_file-44.yml | timeout | 3.478 | Base 44.990 s, then k = 1 step |
| hardness/hardness_wrappers_wrapper_s_file-44.yml | timeout | 3.288 | Base 42.763 s, then k = 1 step |

Every task uses ILP32. Each run used its `.yml` input file and data model,
`unreach-call.prp`, `--incremental-bmc --k-induction`, a 60-second external
KILL limit, and at most ten tasks at once. Times include compilation and are
only guides on this shared machine; the final batch overlapped ctest. The claim that all six still time out
is stale for this starting checkout: three already finish. The walkers take
roughly 0.004–0.015 s; solving dominates. The final base/step solve times are
0.227/0.238, 0.164/0.475, 0.094/0.055, 0.150/0.555, 2.813/0.475 and
2.647/0.459 s respectively, in table order.

## Dumps and ablation

Dumped each task using `--dump-smt-only --max-k-step 1 --dump-dir DIR`.
Starting dumps are under `build-codex/issue1430/{sp_file-131,sp_file-135,
sp_file-176,sp_file-31,sp_file-44,s_file-44}/`; final dumps use the `final-`
prefix. Each directory holds `formula-k1.smt2`, `step-k1.smt2` and the log.
The starting step formulas are 46–83 KB. The local `solve` helper parses
SMT-LIB with the cached Bitwuzla library and permanent BV CNF scope.

The starting step dump asserts the exact division and FP abstraction
equations, unlike the first live inductive query. Removing division equations
retains the existing unknown division functions; replacing FP add/sub/mul/div
by distinct unknown functions preserves the operand and rounding sorts. These
are diagnostic over-approximations, not verifier changes. An UNSAT result is
useful; SAT here is not a program counterexample. The 15-second ablations are
recorded in `build-codex/issue1430/ablations.json`:

| Starting step dump | Exact | Without division equations | With FP arithmetic abstracted | Both |
| --- | --- | --- | --- | --- |
| sp-131 | timeout | UNSAT 0.785 s | timeout | UNSAT 0.789 s |
| sp-135 | timeout | timeout | SAT 1.206 s | SAT 0.584 s |
| sp-176 | UNSAT 2.154 s | UNSAT 0.841 s | UNSAT 2.105 s | UNSAT 0.828 s |
| sp-31 | UNSAT 1.656 s | UNSAT 1.581 s | UNSAT 1.571 s | UNSAT 1.574 s |
| sp-44 | timeout | timeout | timeout | UNSAT 0.466 s |
| s-44 | timeout | timeout | timeout | UNSAT 0.926 s |

sp-131 retains three-way pointer-derived reads and divisions, but its existing
sound division abstraction already proves the claim. No new pointer fold is
needed to answer it. sp-176 also needs no change to finish, and sp-31 has no
integer division in its step dump. The remaining live timeouts involve float
loads whose bytes have stopped folding through memory joins.

The base dump includes the open-loop unwinding violation, so solving its full
OR merely gives SAT quickly. For file-44, selected only the reach_error part
of that final disjunction, retaining the local let bindings and all earlier
constraints. Both original base property queries reach 60 s in the standalone
solver. Abstracting their FP arithmetic also reaches 60 s; the base has no
abstract division equations to drop. The live solver has earlier walk/query
state, so standalone times need not match its 43–45 s. Results are in
`base-property-ablations.json`.

Also tried exact read-over-write expansion on the dumped arrays, including
choices. It speeds some integer queries but does not by itself repair float
sharing: rebuilding a concatenation in the SMT parser cannot recover the
encoder's recorded float/bit-pattern round-trip. Those measurements are in
`read-ablations.json`. The source fold below lets the existing encoder do
that recovery before the formula is built.

Repeating the division-equation ablation on the final dumps gives UNSAT for
all six (0.119–0.539 s; `final-dump-ablations.json`). In particular, the
file-44 dumps change from timeout at 15 s to UNSAT at 0.520/0.539 s while
retaining exact FP arithmetic. This isolates the byte-read fold from any
change to FP arithmetic or the existing division abstraction.

## Cause and exact change

`Terms::read` already skips stores at other constant indices. At a top-level
array choice it finds a common array below those stores, then asks a dry
`Join::Check` read whether to rebuild the value. That dry read deliberately
refuses nonlinear guards. It can therefore refuse an unchanged byte even
when both sides below a costly guard store only at other indices. The byte
stays a solver-array select and the encoder cannot reassemble the original
float term.

For example, sp-44's original step has `@def106` comparing
`fp.sub(x, ite(y < 0, -y, y)) >= z`. The property builds `@def139` from the
same subtraction, but x is reloaded as two original extracted bytes and six
selects through the final joined memory array. Its value is x, yet its term
is different. This duplicates a double-precision arithmetic comparison.

First, try the existing `Join::Same` read on the shared array before the dry
rebuild check. This search returns a value only if both sides agree, so it
introduces no arithmetic guard. That part alone proves sp-135 in about
0.7 s, while both file-44 tasks still time out at 60 s.

Second, apply the common-tail shortcut inside `Join::Same` as well as at the
top. Otherwise each shared tail is traversed twice at every nested join and
the existing 256-node budget runs out. Visiting an identical shared tail
once recovers all the unchanged float bytes in file-44. The final dump has
one subtraction comparison per iteration instead of separate store/property
comparisons. All six now prove at k = 1. No arithmetic abstraction, float
identity, solver setting, or budget limit changed.

Soundness follows from read-over-write at unequal constant indices and
`select(ite(c,A,A),i) = select(A,i)`. The shortcut compares actual array terms,
never just their provenance. Unknown indices remain barriers. If the search
cannot recover one equal value, the existing exact fallback remains. The
same-value attempt uses a bounded copy of the remaining budget; it builds no
new byte choice. The rebuild dry check still keeps genuinely different
values under nonlinear guards in arrays.

## Validation

The updated `store_reads` unit test fails against the starting implementation
at its new unchanged-byte identity assertion and passes with the fix. It
also covers eight nested shared joins, solver equivalence to raw array reads,
a symbolic alias barrier, and the existing different-valued costly-guard
fallback. Updated an existing 32-level shared-tail test that previously
expected budget exhaustion: it now expects the recovered value. Existing
600-store tests still exercise budget fallback.

`load_unchanged_float.c` is a small unsigned-product/float-load C check under
`unreach-call.prp`. It proves before and after (about 0.1 s verifier time),
covering preservation through unrelated joined stores. Compiled it natively
with clang `-O1 -g -fsanitize=address,undefined` and a deterministic builtin
provider: 100,000 iterations pass with no sanitizer report. Inputs include
both signs and stay finite. LeakSanitizer requires ptrace access unavailable
here; reran with `ASAN_OPTIONS=detect_leaks=0`, retaining ASan and UBSan.

The full 72-task comparison gives 60 SUCCESSFUL / 12 timeouts before and
63 SUCCESSFUL / 9 timeouts after. Every `.yml` expects true; no FAILED or
contradictory SUCCESSFUL result occurred, and no starting proof was lost.
The remaining
nine timeouts are the functionizing tasks addressed separately by PR #1474;
its changes were not brought into this branch.

The vereda suite passes.

Follow-up issues: none; the nine functionizing timeouts are #1429's (PR #1474).
