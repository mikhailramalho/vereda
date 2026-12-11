# Scoped modular affine substitutions: measured and reverted (#1478)

Both tested variants failed the requested loss-free criterion. Verifier and
test changes have been reverted; only this survey and the local report remain.
The soundness argument below records the reasoning written before coding.

## Soundness argument, before implementation

The step's `candidates` builds every preservation obligation before strengthening
the arrivals' guards. Only after those checks may an arrival acquire substitution
facts from the candidates assumed at that header. The facts travel with that
arrival, through the existing persistent facts map and intersection at joins;
they must never enter the global term cache as unconditional equalities.

For an unconditional singleton candidate sum(a_i*x_i) = b modulo 2^w,
a coefficient +1 or -1 permits isolating that operand using only w-bit
addition, subtraction and multiplication. No division, sign extension, or
mathematical integer equality is inferred. Non-singleton, conditional and
explicit-remainder candidates are excluded. Only a leaf is replaced, and a
replacement containing that leaf is rejected. Existing facts are applied to
operands before constructing the replacement.

Encoder::value already follows equality facts before building instruction
terms. Substituting an equal w-bit value preserves the exact signed and unsigned
interpretations of that operand, including wrap-around. Overflow predicates
remain the existing predicates on instruction operands: no overflow fact about
the arithmetic used to express the replacement is inferred. In particular,
x*c's nsw obligation is still checked on x and c; a modular expression for x
does not establish that any mathematical intermediate is representable.

Candidate checks at the next header may use hypotheses from the preceding
header, as induction requires, but cannot use the candidate postcondition at
the header currently being checked. All substitutions are installed after all
checks there, including inner-bound checks.

## Why the cohencu first step regressed

Ran both original binaries with the same input, `--incremental-bmc
--k-induction -m32 --property-file no-overflow.prp --max-k-step 1
--dump-smt-only`. Captured stdout: using `--dump-dir` alone overwrites
`step-k1.smt2` when dump-only mode retries with an additional parity candidate.
The analysis uses the **first 37-check step**, before that retry. The program
uses 64-bit `long long` state despite its ILP32 data model.

The only substituted hypothesis there is `6*n-z=-6 (mod 2^64)`, oriented
`z -> 6*n+6`. The later parity candidate has a non-unit coefficient and is
not substituted. Counts below are syntactic reachable SMT DAG nodes after
resolving `define-const` aliases, not internal AIG/SAT node counts.

| First-step metric | Main | Unrestricted substitution |
|---|---:|---:|
| SMT bytes | 24,155 | 23,967 |
| Definitions | 209 | 210 |
| Unique reachable nodes | 547 | 550 |
| Constant multiplications | 28 | 27 |
| Constant multiplications with a compound operand | 12 | 13 |
| Exact nonconstant multiplications | 0 | 0 |
| Product UF applications, value plus overflow | 39 | 39 |
| Product UF applications with a compound argument | 31 | 37 |
| Exact overflow predicates | 50 | 50 |
| Signed-multiply overflow predicates with a compound operand | 3 | 4 |
| Equalities | 14 | 13 |
| Failed-check disjuncts | 37 | 36 |

Examples of the actual transformation:

- `6*z` becomes `6*(6*n+6)`; its overflow check still tests the wrapped
  operand, `bvsmulo(6*n+6,6)`.
- `z*z` becomes `product(6*n+6,6*n+6)`, and `y*z` becomes
  `product(y,6*n+6)`. These remain UF applications; **no exact nonlinear
  multiplication was introduced**. Thus the suspected product-of-sums issue
  appears in UF arguments, alongside exact constant-times-sum arithmetic.
- After the update, `z+6` becomes `6*n+12`, and `y+z` becomes `y+(6*n+6)`.
  Later linear folding introduces constant multipliers 42, 60, 72, and 108
  on `n`. One corresponding late overflow expression uses `7*z` on main
  versus `42*n` with changed offsets after substitution.
- The source assertion guard `z == 6*n+6` folds away as redundant. One
  candidate-preservation disjunct also folds to false. This is sound but
  changes the Boolean and arithmetic representation seen by preprocessing.

Smaller textual output and one fewer goal therefore did not mean less solver
work: more consumers receive coupled carry/linear cones rather than a leaf.
The exact overflow obligations are retained, not discharged by modular equality.

Query style and retained solver state matter too. With Bitwuzla 0.11.1 and
`--bv-cnf-scope=permanent`, corresponding UNSAT obligations (main disjunct 4,
substitution disjunct 3) take 0.358 / 3.150 s as fresh asserted formulas.
With model production and `check-sat-assuming`, they take 0.461 / 13.194 s.
The all-check OR is quick (0.187 / 0.380 s), so it masks the live verifier's
individual-check problem. Replaying all obligations in one solver takes
4.200 / 22.016 s in forward push/pop order, and 6.965 / 15.998 s in reverse
order. Native-assumption/model-production sequences show the same direction.
These replay orders are diagnostic, not a claim to reproduce the driver's
exact internal check order or its full 30-second live stall.

Partial inverse rewrites of only UF arguments, only the affine RHS nodes
used by arithmetic, or both still take 2.876, 3.459, and 3.209 s on the
asserted substitution obligation. They do not undo all downstream linear
folding or restore the removed equality guard. There is no evidence for a
single isolated operator being the whole cause. The diagnosed problem is
the coupled expanded representation and its assumption/context sensitivity.

## Restricted variant

Tested a structural restriction: after canonicalizing the RHS through facts,
accept only a same-width constant or an actual builder-created variable.
Opaque solver operations are not classified as variables. Larger expressions
retain their original candidate guards. The rule uses no task identity,
solver timing, budget, or switching heuristic. It is a subset of the sound
substitution above and does not move an affine cone into consumers.

All three cohencu dump-only formulas (base and both k=1 step attempts) become
**byte-identical to main**. The targeted losses are repaired:

| Cohencu task | Unrestricted main / change | Restricted main / change | Repeat main / change |
|---|---:|---:|---:|
| cohencu-ll_valuebound1 | 6.018 SUCCESSFUL / T | 3.326 SUCCESSFUL / 3.305 SUCCESSFUL | 3.015 SUCCESSFUL / 3.010 SUCCESSFUL |
| cohencu-ll_valuebound2 | 21.954 SUCCESSFUL / T | 14.125 SUCCESSFUL / 14.082 SUCCESSFUL | 12.767 SUCCESSFUL / 12.643 SUCCESSFUL |

The large `difference_false` regression is repaired too: restricted suite
times are 5.32 s (64-bit) and 2.81 s (32-bit), versus 191.53 and 173.64 s
in the unrestricted suite. However, even a leaf alias can change UF argument
sharing and solver search. Both ps5 and ps6 assume `y=c`; ps5 benefits but
ps6 remains slower. A non-expanding representative is not a runtime guarantee.

## Full paired measurements

The task list is the 575 nla-digbench and nla-digbench-scaling no-overflow
tasks. Each variant has a fresh 575-task paired run against main (4efb5fc4),
using each worktree's own frontend, LLVM 23 clang,
`no-overflow.prp`, `--incremental-bmc --k-induction`, and the YAML data model.
All 575 YAMLs are ILP32. Every launch and descendant uses CPUs 0–19, each
task has an external 30-second KILL timeout, and at most 20 tasks run at once.
There is no build/ctest overlap with benchmark batches. Per-task directories
isolate witnesses. Killed processes count as timeouts even if a verdict was
printed before cleanup. Times below include frontend compilation; T means
the external cutoff. Cross-cohort absolute timing differences are not speedup
claims: compare each variant with its paired baseline and repeats.

| Cohort | Main SUCCESSFUL / FAILED / timeout | Change SUCCESSFUL / FAILED / timeout | Gains / losses |
|---|---:|---:|---:|
| Unrestricted | 351 / 55 / 169 | 351 / 55 / 169 | 3 / 3 |
| Constant/variable only | 359 / 58 / 158 | 360 / 58 / 157 | 3 / 2 |

Neither cohort has a wrong verdict, opposite definitive answer, error, or
UNKNOWN. The unrestricted run finishes 406 tasks per binary. Its full list
of changed outcomes is retained here:

| Task | Expected | Main | Change |
|---|---|---:|---:|
| nla-digbench/ps5.yml | false | T | 28.325 FAILED |
| nla-digbench-scaling/ps3-ll_valuebound20.yml | true | T | 14.334 SUCCESSFUL |
| nla-digbench-scaling/ps5-ll_unwindbound10.yml | true | T | 28.468 SUCCESSFUL |
| nla-digbench/ps6.yml | false | 26.279 FAILED | T |
| nla-digbench-scaling/cohencu-ll_valuebound1.yml | true | 6.018 SUCCESSFUL | T |
| nla-digbench-scaling/cohencu-ll_valuebound2.yml | true | 21.954 SUCCESSFUL | T |

The restricted run finishes 417 on main and 418 with substitution. Every
changed outcome was repeated once, as were all previously discussed cases:

| Task | Expected | Main | Change | Repeat main | Repeat change |
|---|---|---:|---:|---:|---:|
| nla-digbench/ps5.yml | false | T | 18.417 FAILED | 29.202 FAILED | 15.364 FAILED |
| nla-digbench-scaling/egcd3-ll_valuebound20.yml | true | T | 29.936 SUCCESSFUL | 24.819 SUCCESSFUL | 24.806 SUCCESSFUL |
| nla-digbench-scaling/ps3-ll_valuebound20.yml | true | T | 13.104 SUCCESSFUL | T | 8.036 SUCCESSFUL |
| nla-digbench/ps6.yml | false | 17.036 FAILED | T | 14.922 FAILED | 25.244 FAILED |
| nla-digbench-scaling/ps5-ll_valuebound10.yml | true | 27.549 SUCCESSFUL | T | 17.727 SUCCESSFUL | 19.728 SUCCESSFUL |

The restricted cutoff losses recover under the lighter repeat load, but
their timing losses persist: ps6 takes 14.922 / 25.244 s, and scaling
ps5 valuebound10 takes 17.727 / 19.728 s. The egcd gain is cutoff-sensitive;
its repeat takes 24.819 / 24.806 s. The ps5 counterexample remains faster
but main also finishes in its repeat. The ps3 gain persists (main timeout,
restricted 8.036 s). Scaling ps5 unwindbound10 finishes on both in this
restricted cohort and its repeat. These repeats do not replace the full
575-task workload, which still has two losses.

## Validation

Both variants passed the vereda suite, with unit tests over widths 8, 32 and
64, aliases, constants, rejected expansions, scoped restoration and exact
overflow semantics, and a cohencu-shaped C test proved at k = 1 that runs
clean natively under ASan and UBSan. Neither variant gains without losses
over the 575 tasks, so both were reverted; no verifier code changes here.

Follow-up issues: #1478 stays open. What remains is to represent the step's
assumptions so a substitution does not grow the queries the solver finds
easy; no implementation is kept.
