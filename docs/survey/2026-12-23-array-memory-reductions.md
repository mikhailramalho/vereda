# Array task diagnosis and constant-step memory reductions

## Baseline and plan before implementation

The nightly 51246839611 list has 95 property rows (93 files, nr3 and
nr5 each have two properties). I replayed the wrapper on d38c9237c with
LLVM 23.1.6, the specified data model and property, --incremental-bmc
--k-induction --max-k-step=1 --dump-ir-too --dump-smt-only. I ran the
resulting queries with Bitwuzla and inspected the claims and models.
The first step is SAT on 92 rows. These queries include candidate checks
so a satisfying model need not violate the final assertion. Three had
no step. In condnf, all three loops summarise and the base admits
a value above N. In indp3 and indp4 all five and four loops respectively
summarise but the polynomial base queries exceeded the four-second
diagnostic budget. A successful summary does not guarantee a cheap proof.

The rows below partition the 95 tasks. Counts are upper bounds on gains,
not predicted solver successes. Summary counts refer to distinct loops reported by the initial base
walk in dump mode. A cut can prevent reaching later loops. Actual
solving can eliminate a cut or expose additional summaries.

* Uniform reductions (34 FPI). conda, condg, modn, modp, res1/2 with and
  without o, s1–5if, s1–5lif, s1–5 followed by 2if, sina1–5, ss1–4, ssina,
  indp5. In s1lif and s12if the initial fill and conditional map already
  summarise. In s1if only the fill does. In sina1 the first loop itself
  stores through a fixed address. The accumulator remains an alloca and
  the induction step can assign it unrelated bytes. In s1lif the first
  index is N, the reduction index is N−1 and the accumulator bytes encode
  0x10100001 rather than 2(N−1) at N=0x08080000. Extend Loops::match
  and Walk::summarise to prove an exact constant *per execution* delta
  at arbitrary index and accumulator, including through prior array
  summaries. Keep all body checks at the exact representative prefix.
  Start here. Products in ss and indp5 can still be expensive.
* Bounded reductions (10 FPI). brs1/2 and ms1/2 each summarise the fill
  but the first iteration resets the accumulator and the step has an
  arbitrary partial sum. Extend the checked fold bounds in Walk::summarise
  to memory cells, peeling the initial reset. Use inequalities on the
  remaining addends rather than assuming equality for variable elements.
* Carried array recurrences (14 FPI). eqn1/2 have two summary visits
  in the short dump, ifeqn1/2 have none. The same split holds for
  sqm, nsqm and their -if forms. Reading the preceding written cell
  violates Walk::provesFrame independence. The step lacks the polynomial
  relation for prior elements. Extend analysis/recurrences.cpp with
  inductively checked successive differences for array prefixes.
* Polynomial identities (3). indp3/4 as above need modular polynomial
  normalization in encode/terms.cpp. array_tiling_poly6 has no base
  summary at k=1. Its 64-bit recurrence lacks a proven 32-bit byte
  span. Preserve the span proof before simplifying the polynomial.
* Nested and tiled writes (18). nr3/4/5 including the two overflow rows,
  pr2–5, pnr2–5, mbpr2–5 and array_tripl_access_init_const. nr3/4
  reach inner summaries but still have an outer cut. pr2/pnr2 have no
  summary and pr3/pnr3 reach a summary with a missing coverage fact.
  The frame contract allows one cell, not a tuple of offsets. Extend
  Loops::match and Memory::summarise with disjoint tile writes, proving
  span, all lanes and any residual prefix. The step can currently pick
  unconstrained cells or fail an inner unwind obligation.
* Overlapping rewrites (5). rew, rewnif, rewnifrev, rewnifrev2, rewrev
  have no summaries. Adjacent stores overlap across iterations and the
  step leaves prefix bytes arbitrary. Model the final writer of each
  element, separately proving boundary elements in Walk::provesFrame.
* Multiple outputs (5). Both array_init_pair_symmetr variants, tcpy,
  array_tiling_tcpy, revcpyswp2. Only tcpy reaches a summary (its
  initial fill). Separate outputs or opposing strides exceed one
  affine destination. A multi-output frame proof and simultaneous
  Memory::summarise updates could avoid unconstrained copies in the step.
* Early exits and relational bounds (5). array_init_var_plus_ind and
  variants 2/3 have nondeterministic break exits and no base summaries.
  array_init_nondet_vars and array_min_and_copy_shift_sum_add each have
  one. Preserve the actual exit index and relational bounds between
  scalars and written elements via analysis/candidates.cpp. The minimum
  also needs a universally checked lower bound before the final sum.
* condnf (1 FALSE). The SAT base model has N=268435456 with element zero
  equal to N+1. The wrapper printed the failure trace but timed out
  before the final verdict while producing a witness.


For comparison these are the first *actual* base cuts by program loop
number (starting from zero), using the ordinary solving schedule.

| First cut | Cases | Rows |
|---|---|---:|
| 0 | cav19 except min, eqn/ifeqn, both square families, modn/modp, sina1, mbpr, pnr, pr, revcpyswp2 and rew variants | 45 |
| 1 | both overflow checks, all nr reachability, tcpy, brs, ms, s1if through s5if, condg, res1o, res2, sina2, sina4, ss group and cav19 min | 31 |
| 2 | conda, s1lif through s5lif, s12if through s52if, res1, sina3, sina5 | 14 |
| 3 | res2o | 1 |
| 4 | indp5 | 1 |
| None before timeout | condnf, indp3, indp4 | 3 |

## Mechanism

The earlier [array-content audit](2026-12-12-array-induction-options.md)
recommended pairing a proven array fill with a scalar recurrence.
Here the exact base walk can exploit the same idea without synthesizing
a quantified invariant. The entry memory already includes each completed
fill, possibly conditional, so a representative load sees its lambda.

For a loop with an exact exit count T, restrict writes to one full
integer stack cell on every completed iteration. No calls, early exits,
or nested loops are admitted. The cell need not have been promoted to
SSA. Symbolically execute iteration 0 from a scratch state with the cell
set to zero to propose D. This proposal can depend on immutable input
values. Then, using an independent symbolic X for that cell and an
arbitrary k in [0,T), prove that all paths return to the latch with
the stored value X+D. Both probes check that every load sees either
that complete cell or an independent object. An incomplete or failed
proof leaves the loop to ordinary execution. In particular observing
a constant first element alone is insufficient.

Induction on k now gives the exact modular value initial + k*D.
The normal checked representative iteration runs with that value and
retains the existing loop trace. Publish initial + T*D only for nonempty
loops, preserving the full original memory when T=0. The proof is limited
to unreach-call base walks. Integer wrap is in the accumulator width.
The separate overflow checks, unknown effects and induction hypotheses
continue down their existing paths.

## Results

Local comparison on sv-benchmarks eb5dbd4c217, the same d38c9237c
baseline, Release binaries, LLVM 23.1.6 and camada 0.27. The two
no-overflow rows use the corresponding property file. Each run used the
wrapper, the task's YAML architecture and a 60 s wall limit with up to
ten tasks in parallel on CPUs 20–29. Both builds got --incremental-bmc
--k-induction --unlimited-k-steps explicitly. The baseline was run while
building the patch and the patched run overlapped CTest, so summed wall
times include contention and are not a CPU comparison.

| Build | Correct TRUE | Correct FALSE | Wrong | Timeout | Summed wall s |
|---|---:|---:|---:|---:|---:|
| Main | 0 | 0 | 0 | 95 | 5719.3 |
| Reduction proof | 28 | 0 | 0 | 67 | 4052.8 |

Every new proof completed at k=1. Wall times spanned 0.61–1.72 s,
median 0.72 s. The gains are conda, condg, modn, modp, res1, res1o,
res2, res2o, s1if through s5if, s1lif through s5lif, s12if through
s52if and sina1 through sina5. In particular this proves s4if, s5if and
res2o from the four initial targets of #1736. The fourth, zero_sum_const1,
is outside these 95 and already succeeds by k-induction on main.

The other six potential gains illustrate the limits of this mechanism.
ss1–4 and ssina now summarise every loop and reach the solver in
30–56 ms of walk time. Their nonlinear exit queries still time out.
indp5 exceeds the budget in the walk itself, where the proof must settle
a polynomial identity. The FALSE row still times out during replay.

Ten additional small controls at both 32 and 64 bits produced eight
correct safe results and twelve correct violations. These included
wraparound, a conditional update, a later nonuniform input, an alias of
the accumulator and an update dependent on the accumulated value.
The regression cases cover zero iterations, conditional addition followed
by subtraction, failure of a proposed constant step, and a body violation.

Full CTest with ten workers took 1,032.78 s for 16,167 entries. Initially
13,496 passed, 2,667 skipped and four needed reruns. Two were the
newly successful FUTURE case affine_hull_outer_loop_safe at both widths.
Both passed after promotion to CORE. The local CMake configuration passed
/usr/bin/cc (GCC) to guarded_witness, and source_invariants hit its
60 s harness limit. Both scripts passed directly with Clang 23. That
leaves 13,500 passes including reruns, 2,667 skips and no outstanding
failures.

Follow-up issues: #1736
