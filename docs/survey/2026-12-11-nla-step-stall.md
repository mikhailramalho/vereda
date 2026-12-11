# NLA no-overflow timeouts: later steps and reachable base queries (#1442)

The first step solve finishes on all first 12 entries of the supplied shuffled
list. Six are in later step solves at 30 seconds; six are in base solves.
There is no step-walk or base-walk stall. The surviving integer step queries
contain **zero exact products of two unknown operands and zero divisions**.
They do contain constant multiplications, signed overflow predicates,
congruence constraints on product functions, and long chains of assumed
iterations. There is no single small exact fix demonstrated for this sample.
No verifier code or regression expectations were changed.

## Method and reproducibility

Measured 2026-12-11, worktree main commit `4efb5fc4`, also the commit printed
by the requested x-1386 baseline. Used its `vereda.py` and
`build-codex/vereda`, LLVM 23 clang, each YAML's data model, and
`--property-file /home/mgadelha/tools/sv-benchmarks/c/properties/no-overflow.prp
--k-induction`. The baseline uses its default incremental BMC. Each of the
12 subprocess groups had `gnutimeout -s KILL 30`; at most 12 ran together.
Every launch and descendant was restricted to CPUs 0–19 with taskset.
All 12 returned -9 (external kill), without a verification verdict.

Local evidence is retained in `scratch/1442/` (ignored, not proposed for
commit): `run.py`, `dump.py`, `replay.py`, `ablate.py`, `individual.py`,
`target.py`, `fp.py`, `hypotheses.py`, `linear.py`, and numbered task directories.
Each directory has the exact argv in `command.json`, `baseline.log`,
`result.json`, dump logs, and SMT/JSON results. These are local reproduction
artifacts, not prerequisites for understanding the findings below.

Dumps were obtained both with `--dump-smt-only --dump-dir <task>/dump
--max-k-step <stalled-bound>` and a separate 30-second
`--dump-smt-too --dump-dir <task>/live` replay. Dump-only does not solve or
drop candidates, so it does **not** reproduce adaptive bound progression or
candidate retries. Prefer live dumps at the measured bound; the bresenham
k=31 step came from dump-only because the replay had not reached that step.
Timing can move a run between the last base and step phases.

The standalone solver is
`/home/mgadelha/tools/camada/build/deps/install/bin/bitwuzla`, version 0.11.1,
run with `--bv-cnf-scope=permanent` and an external 60-second kill, at most
12 at once. These are single wall-clock observations on a loaded machine,
not controlled speedup claims. Some later ablations overlapped the build
or ctest. A cutoff means no answer within that experimental limit, never
an algorithmic switching rule.

## Where the baseline's 30 seconds go

Times below sum **completed** log entries, in seconds. They exclude the
unfinished solve, compilation, preparation, and other overhead. In particular,
a small sum does not mean the run was idle: it was inside the last solve.
All bounds shown are actual final baseline progress lines.

| # | Task, relative to sv-benchmarks/c | Base walk | Base solve | Step walk | Step solve | First step solve | Unfinished phase |
|---|---|---:|---:|---:|---:|---:|---|
| 1 | recursified_nla-digbench/recursified_mannadiv | 0.229 | 23.071 | 0.131 | 0.976 | 0.016 | base solve k=29 |
| 2 | nla-digbench-scaling/ps5-ll_unwindbound100 | 0.009 | 0.001 | 0.012 | 3.559 | 0.318 | step solve k=7 |
| 3 | nla-digbench-scaling/fermat1-ll_unwindbound5 | 0.009 | 2.361 | 0.055 | 0.833 | 0.027 | base solve k=3 |
| 4 | termination-nla/sqrt1-both-nt | 0.029 | 0.000 | 0.856 | 20.896 | 0.006 | step solve k=2047 |
| 5 | termination-nla/cohencu3-both-nt | 0.011 | 0.000 | 0.004 | 0.666 | 0.009 | step solve k=15 |
| 6 | nla-digbench-scaling/fermat1-ll_unwindbound100 | 0.040 | 2.361 | 0.055 | 0.840 | 0.027 | base solve k=3 |
| 7 | nla-digbench-scaling/bresenham-ll_unwindbound100 | 0.039 | 12.987 | 0.121 | 6.563 | 0.026 | base solve k=31 |
| 8 | nla-digbench-scaling/egcd-ll_unwindbound100 | 0.144 | 3.614 | 0.279 | 23.123 | 0.069 | base solve k=31 |
| 9 | nla-digbench-scaling/sqrt1-ll_unwindbound100 | 0.014 | 0.004 | 0.087 | 17.365 | 0.044 | step solve k=63 |
| 10 | nla-digbench-scaling/freire2_valuebound100 | 0.004 | 6.134 | 0.008 | 11.804 | 11.804 | step solve k=3 |
| 11 | nla-digbench-scaling/fermat1-ll_unwindbound20 | 0.041 | 2.369 | 0.055 | 0.832 | 0.027 | base solve k=3 |
| 12 | recursified_nla-digbench/recursified_ps2-ll | 0.025 | 0.017 | 0.057 | 29.720 | 0.013 | step solve k=55 |

For #2 about 26 seconds remain in the unfinished k=7 step; for #5 about 29
seconds remain in k=15. For #4, completed step solves already consume 20.896
seconds, including 11.054 at k=1023, before the k=2047 solve starts. For #12,
29.720 seconds are completed step solves: the issue is repeated inconclusive
steps, not one first-step hang. The three Fermat variants all reach the base
solve at k=3; treating them as step stalls would misdiagnose this sample.
Freire2's k=1 step prints `FP abstraction SAT; solving exact step` and takes
11.804 seconds; its next k=3 step has not printed that fallback line at cutoff.
Thus a hard exact dump is not evidence that the live k=3 solve reached refinement.

## What is actually in the step dumps

Counts are textual operator occurrences in the complete dumped definitions
and assertions, including definitions outside the selected check's dependency
cone. They are not the number of SAT calls or necessarily reachable circuit
nodes. All `bvmul` occurrences in this table have a literal operand. UF means
applications of `step.product.*`; overflow counts the exact `bv*o` predicates.
Dump disjuncts can differ from the walk's checks because false/duplicate
checks fold, and their printed order need not be solver check order.

| #, bound | Walk checks | Dump disjuncts | Constant bvmul | Product UF | Exact overflow predicates | Exact division/remainder |
|---|---:|---:|---:|---:|---:|---:|
| 1, 29 | 7 | 7 | 0 | 60 | 150 | 0 |
| 2, 7 | 38 | 36 | 67 | 208 | 57 | 0 |
| 4, 2047 | 10 | 9 | 9715 | 4096 | 10240 | 0 |
| 5, 15 | 8 | 7 | 79 | 64 | 64 | 0 |
| 7, 31 | 22 | 1 | 0 | 192 | 385 | 0 |
| 8, 31 | 29 | 28 | 0 | 384 | 418 | 0 |
| 9, 63 | 20 | 1 | 296 | 256 | 257 | 0 |
| 10, 3 | 13 | 13 | 12 | 32 | 16 | 0 |
| 12, 55 | 6 | 6 | 76 | 112 | 224 | 0 |

#1, #7, and #8 are included even though their final baseline phase is base
solve, to characterize their cumulative step cost. #10 additionally has FP
operations and FP abstraction constraints. Most scaling tasks use 64-bit loop
state even under ILP32; termination-nla sqrt1 and cohencu3 use 32-bit state.
Recursified ps2 reads its 64-bit state from byte arrays.

Comparison with the product-abstraction work tracked by #1363 (the issue
text also mentions #1364): the mechanism described in
`2026-12-10-step-product-abstraction.md` is present. Variable-variable
multiplications and their overflow tests are unknown functions in the step.
For ps5, constants 6, 15, 10, and 30 remain exact; multiplication by -1 also
appears in modular candidate formulas. Re-abstracting already abstract
nonlinear multiplication is therefore not the diagnosis.

The initially proposed candidates are:

| Tasks | Candidate hypotheses from the baseline log |
|---|---|
| 2 | y - c = 0 (modulo 2^64) |
| 4 | 2a - t = -1 and (-2^31)t = -2^31 (modulo 2^32); the latter fixes t odd |
| 5 | 6n - z = -6 and (-2^31)z = 0 (modulo 2^32); the latter fixes z even |
| 9 | 2a - t = -1 and (-2^63)t = -2^63 (modulo 2^64); t odd |
| 1, 7, 8, 10, 12 | No initially logged candidate |

These are candidate assumptions whose preservation must be checked, not
unconditional invariants. Source assertions and previous no-overflow checks
also constrain assumed iterations. The Fermat runs additionally propose inner
header candidates during k=1 retries; their later blocker is the base solver.

## Standalone ablations

The baseline step solves checks individually (`solver::decide`, single-property
mode), whereas the SMT dump asserts the OR of all failed checks. Both must be
examined: a quick SAT of that OR can avoid an expensive earlier check, so it
does not imply that the verifier's step is quick. Dump-only also includes exact
FP/division refinement equations, whereas the first live query is abstract.

For the following diagnostic transformations, constant multiplication results and exact multiplication-overflow predicates
(or all exact overflow predicates) are replaced by fresh values of the same sort.
Independent products replace each syntactic product UF application by a fresh
value, dropping its functional consistency. Identical named definitions still
share that fresh value. This overapproximates those operations; no SAT result
is used as a program counterexample or an implementation correctness result.
The constant-multiplication variant removes both bvmul and exact multiply-overflow
predicates. A narrower ps5 disjunct-1 follow-up removes only bvmul: SAT in
0.561 seconds, versus SAT in 6.574 seconds when removing only multiply-overflow
predicates. Thus the bvmul result encoding itself contributes materially.
The full dump definitions are retained, letting Bitwuzla discard unused ones.

| # | All-check OR, original | Without constant multiplications | Without exact overflow predicates | Independent product applications |
|---|---:|---:|---:|---:|
| 1 | SAT 0.589 | SAT 0.601 | SAT 0.365 | SAT 0.241 |
| 2 | SAT 15.706 | SAT 0.481 | SAT 3.279 | SAT 9.930 |
| 4 | >60 | >60 | SAT 52.648 | >60 |
| 5 | SAT 0.167 | SAT 0.146 | SAT 0.126 | SAT 0.110 |
| 7 | SAT 1.171 | SAT 1.188 | SAT 2.350 | SAT 0.478 |
| 8 | SAT 20.088 | SAT 19.922 | SAT 39.833 | SAT 1.302 |
| 9 | SAT 6.239 | SAT 3.652 | SAT 2.920 | SAT 6.307 |
| 12 | SAT 9.667 | SAT 1.721 | SAT 0.765 | SAT 4.361 |

Removing division is byte-equivalent for these integer dumps and cannot be
the cause. Its control runs range from SAT 0.168 seconds (#5) to >60 (#4).

To expose the cost hidden by the combined OR, individual disjuncts were run
in printed order until the first SAT or 60-second cutoff. The selected slow
ones were then ablated separately. Indices below are zero-based **dump**
indices; they do not claim to identify the live solver's current check.

| #, selected disjunct | Original | Without constant multiplications | Without exact overflow predicates | Independent product applications |
|---|---:|---:|---:|---:|
| 2, 1 | SAT 37.524 | SAT 0.648 | SAT 5.823 | SAT 16.749 |
| 4, 1 | >60 | SAT 30.247 | SAT 24.163 | SAT 52.703 |
| 5, 2 | >60 | SAT 0.607 | SAT 0.256 | UNSAT 18.062 |
| 8, 0 | >60 | >60 | SAT 52.112 | SAT 13.845 |

In the preceding individual scan, #2 disjunct 0 is UNSAT in 0.015 seconds;
#5 disjuncts 0 and 1 are UNSAT in 0.014 and 0.369 seconds, then disjunct 2
exceeds 60. Thus seven total disjuncts do not explain cohencu3: one individual
arithmetic obligation is sufficient. The ps5 and cohencu3 measurements identify
constant linear arithmetic and its overflow encoding as dominant obstacles;
independent product functions alone do not remove them. Egcd instead has zero
exact `bvmul`, and dropping product congruence makes the selected query finish:
its remaining problem involves UF consistency plus exact add/sub overflow and
path hypotheses. Sqrt1 at k=2047 combines a large iteration chain with these
constraints: removing any one suspected class does not make its full OR quick.
For recursified ps2, the full query already finishes under 60 seconds; the
constant-product/overflow ablations help, but the 30-second verifier run mostly
pays for many previous inconclusive rounds and retained solver state.

A coarse experiment replacing all unsigned unit-range tests by true (including
potential obligations) did not resolve the slow sqrt1 or cohencu3 checks and
was not used as evidence of candidate-only removal. Likewise, replacing all
equalities, including those in goals, is not a sound weakening in negative
positions; those exploratory results are excluded from the causal tables.
A separate polarity-aware experiment removes positive unit-range hypotheses
while retaining negated goals; its results are recorded below. This diagnostic
matches the unit-range family of candidate formulas, rather than using a
new verifier option to remove a named candidate.

| Selected query | Positive unit-range hypotheses removed | Result |
|---|---:|---:|
| ps5, disjunct 1 | 8 | SAT 26.373 s |
| termination sqrt1, disjunct 1 | 4096 | >60 s |
| cohencu3, disjunct 2 | 32 | >60 s |
| scaling sqrt1, sole disjunct | 0 | SAT 13.201 s (no effective ablation) |

Candidate unit-range hypotheses therefore do not by themselves explain the
hard sqrt1 and cohencu3 checks. The scaling sqrt1 result gives no information
about removing its candidates because no matching atom occurs in that selected
Boolean dependency cone. All removals keep the original bit-vector terms and
negated candidate goals; the diagnostic is still broader than removing only
metadata-tagged candidate assumptions.

Freire2 needs a separate account. Its k=3 exact dump has 225 assertions,
including four direct equalities connecting abstract FP results to exact FP
operations, plus repeated FP abstraction side constraints (NaN constraints,
ranges, etc.). It exceeds 60 seconds standalone. Each of removing integer
constant multiplications, overflow predicates, or product consistency still
exceeds 60. Removing just the four direct exact FP equalities **also** exceeds
60. Removing all 224 side assertions and retaining the final failed-check OR
is SAT in 9.644 seconds. Thus the accumulated FP constraints collectively make
the query hard; these measurements do not isolate exact refinement alone or
one FP operator. The live k=3 query can already be slow before refinement.
This is distinct from the constant-linear-arithmetic obstacle in ps5/cohencu3.

## Exact changes worth investigating, and decision

1. Add a step-specific aggregate query for the eligible failed-check
   disjunction. UNSAT discharges all selected obligations. On SAT, inspect the
   model and select an actually true failed check; if it is a candidate,
   preserve the current drop/retry rules and candidate evidence bookkeeping;
   otherwise the step is inconclusive. Do not fall back to proving every
   earlier unrelated check just to locate a witness. Preserve exact FP/division
   refinement and inner-cut obligations. This changes query scheduling exactly,
   without budgets. The cohencu3 OR/individual disparity is evidence for trying
   it, not evidence it improves the full benchmark: sqrt1's OR still times out,
   and six baseline runs are in the reachable base at cutoff. It needs a dedicated
   solver interface/model-selection implementation and broad validation.
2. Canonicalize modular affine equalities assumed in a step into substitutions
   scoped to that hypothesis, so y=c and z=6n+6 share representatives before
   constant arithmetic and UF applications are built. Preserve the equality's
   bit width, wrap semantics, scope, and the separate overflow predicates;
   checking candidate preservation must not assume its postcondition. This
   could remove duplicated linear cones/congruence conditions. It requires
   assumption-aware modular elimination, not a local multiplication rewrite.
3. For freire2, separate FP abstraction constraints from exact refinement in
   dumps and refine only applications whose exact interpretation disagrees
   with the model, retaining a sound abstract-UNSAT proof and exact fallback.
   This is a new refinement mechanism; the data below do not isolate a single
   exact FP operation as the sole cause.

No implementation was selected. Making more products unknown would change the
step abstraction and potentially lose proofs, as #1363 already documents;
it does not address base-solve blockers and is not an exact encoding fix.
The aggregate solver and modular elimination proposals are new mechanisms.
No before/after whole-directory experiment is claimed: the user's condition
for implementing a small exact measured improvement was not met. No time
limits, time-based switches, or heuristics are proposed as verifier changes.

## Validation and limits

No verifier code changed; the vereda suite passes. The live verifier's current
check was not instrumented, so the individual-check experiments name hard
dumped obligations rather than the solver's exact incremental history. The FP
subcauses (freire2) and the reachable base queries remain unisolated.

Follow-up issues: #1478 (scoped modular affine substitution in the step). The
aggregate query with a model-selected failed check is the order question of
#1415.
