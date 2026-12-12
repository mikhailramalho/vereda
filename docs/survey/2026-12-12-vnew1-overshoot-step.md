# Checked unsigned overshoot and affine equalities in the inductive step

Default Bitwuzla proves the ILP32 unreach-call task `loops-crafted-1/vnew1.c`
at bound one in 0.81 s including compilation. The first induction attempt
was inconclusive in 0.012 s. After adding the checked candidates, the
first-loop abstract step was UNSAT in 0.137 s. The second-loop step used
exact confirmation and took 0.493 s. Repeating the run after restoring
the final build took 0.79 s, with step times of 0.137 s and 0.502 s. With the preprocessing option set
globally, the corresponding run took 0.86 s, including 0.145 s and
0.527 s for the two successful steps.

## Exact modular rewrite

The walker folds constant operands into the target and merges coefficients
of identical terms before building a singleton predicate. Let the resulting
target be `r`, the bit width be `w`, and `M = 2^w`. The old general
predicate was the unsigned comparison

    (sum(c*x) - r) mod M < 1

The only unsigned residue below one is zero. Split the coefficient bit
patterns by their sign bit, and let P be the sum of clear-sign-bit terms
and N the sum of `((-c) mod M)*x` over set-sign-bit terms. Since
`sum(c*x) = P - N` modulo M, the predicate is exactly

    P mod M = (r + N) mod M

Both sides use w-bit operations. An empty sum is zero. The minimum signed
coefficient is its own modular negation, so it requires no overflow
exception. The proof does not require the operands, products or sums to
fit in signed or unsigned mathematical integers. A small exhaustive check
compared the two predicates for every pair of coefficients, operands and
target at widths one through three (33,824 assignments).

The rewrite applies to general affine singleton candidates. The walker
keeps its constant and unit-coefficient shortcuts, and uses the existing
range and remainder predicates for other candidates. The unsigned
overshoot producer accepts strict and inclusive upper guards on a positive
stride counter starting at constant zero. Zero satisfies the unsigned
entry ordering for every limit. The resulting modular distance range still
goes through the existing entry and preservation checks.

Only the solver created for an inductive step disables equality
normalization within Bitwuzla variable substitution. This is the solver
that consumes the checked affine hypotheses. The base case, other
backends and other solver clients retain their prior configuration.

## Diagnosis before the walker change

Main at bd20445e reached bound 485 in 60 s. With
the overshoot candidate and the global solver option on ffd89731, the
verifier spent the deadline in the strengthened abstract step at bound
one. Z3 proved the task in 2.55 s on that build.

The input was `loops-crafted-1/vnew1.c -m32` with `unreach-call.prp`,
`--incremental-bmc` and `--k-induction`. Adding `--dump-smt-too`,
`--dump-dir` and `--max-k-step 1` captures the strengthened query in
`step-k1-loop1.smt2` before the timeout. The dump includes temporary
equations for division and remainder. Removing those two assertions reproduces the abstract arithmetic
while retaining the permanent quotient bounds. Z3 returned UNSAT on the
full abstract disjunction in 0.27 s. For diagnosis, each disjunct was also
replayed as an assertion in a fresh Bitwuzla process with permanent BV CNF
scope and equality normalization within substitution disabled. The times
below are process wall seconds. Cutoffs are lower bounds.

| Abstract obligation | Bitwuzla |
| --- | ---: |
| Error on entry to the second loop | UNSAT, 0.07 s |
| Error after a second-loop iteration | cutoff, 12 s |
| Violate the second loop counter bound | UNSAT, 0.08 s |
| Violate the second loop accumulator equality | UNSAT, 0.01 s |
| Full disjunction | cutoff, 12 s |

The fast three-variable projection writes the first-loop invariant as
`3*k + i = 3*n`. The walker represents each of two equivalent candidates
as an unsigned comparison of a modular sum against one. One sum is
`3*k + (-3)*n + i`, the other adds the same terms in a different order.
At 32 bits a sum is unsigned-less-than-one exactly when it is zero.
Moving the negative term across the equality is exact modulo 2³²,
including when products or sums wrap.

Two matched comparisons isolate the cost of that representation.

* The projection took 0.01 s. Giving it an explicit quotient variable with
  the three permanent quotient constraints and the violation `k < q`
  took 0.02 s. Changing only its affine equality to the unsigned
  sum-less-than-one form then hit a 15 s cutoff.
* In the emitted successor-error arm, replacing both versions of that
  affine invariant with the same two-sided equality gave UNSAT in 0.09 s.
  Rewriting only the overshoot bound as `i <= n+2` under the known input
  ranges still hit an 8 s cutoff. Replacing only the two affine predicates
  in the full abstract disjunction gave UNSAT in 0.31 s, with the modular
  overshoot range, quotient facts and all error arms intact. Merely
  comparing each original sum to zero using equality hit a 15 s cutoff
  on both the successor arm and the full disjunction. Restoring the default
  equality normalization on the two-sided rewrite also hit a 15 s
  cutoff on each. Both the encoding and the option mattered in replay.

## End-to-end configurations

| Candidate | Two-sided equality | Step option | Bound-one verdict | Wall seconds |
| --- | --- | --- | --- | ---: |
| off | off | off | UNKNOWN | 0.19 |
| off | off | on | UNKNOWN | 0.19 |
| off | on | off | UNKNOWN | 0.17 |
| off | on | on | UNKNOWN | 0.17 |
| on | off | off | cutoff | 60.00 |
| on | off | on | cutoff | 60.00 |
| on | on | off | cutoff | 60.00 |
| on | on | on | SUCCESSFUL | 0.81 |

With the candidate off, each configuration produced an exact step countermodel at bound one. Rerunning each without the bound cap reached the 60 s deadline. With the candidate on, the three incomplete combinations were still solving the strengthened bound-one step at 60 s. All three changes were needed for the observed default-backend proof.

## Regression and benchmark results

Both fixtures bound the unsigned long input by 31, exercising 32-bit arithmetic at -m32 and 64-bit arithmetic at -m64. The safe loop checks that the remaining count is nonzero. Its twin requires the count to exceed two, which fails for n = 3. A deterministic native harness supplied inputs from zero through 32 at both widths. Clang 21 built each fixture with ASan and UBSan and recovery disabled. LP64 ran directly. The i386 sanitizer executables ran under qemu-i386. Leak detection was disabled because LeakSanitizer cannot use ptrace here. The safe executables returned zero and the unsafe ones trapped at reach_error.

| Fixture | Width | Before | After | ASan+UBSan executable |
| --- | ---: | --- | --- | --- |
| safe | 32 | UNKNOWN 0.30 | SUCCESSFUL 0.27 | exit 0 |
| safe | 64 | UNKNOWN 0.50 | SUCCESSFUL 0.85 | exit 0 |
| false | 32 | FAILED 0.23 | FAILED 0.21 | reach_error trap (SIGILL) |
| false | 64 | FAILED 0.40 | FAILED 0.32 | reach_error trap (SIGILL) |

The sample used the YAML source and data model for unreach-call, incremental BMC and k-induction. It includes vnew1, vnew2 and ten evenly spaced entries from the sorted expected-TRUE YAMLs in each of four suites, excluding the two named tasks from that selection. Main at bd20445e and this change on main at ffd89731 used the same front end and clang. Each run had a 60 s KILL limit. Times include compilation. Some measurements overlapped builds or CTest and are single-run guides.

| Suite | Tasks | Main proofs | Changed proofs | Main cutoffs | Changed cutoffs |
| --- | ---: | ---: | ---: | ---: | ---: |
| loops-crafted-1 | 12 | 4 | 6 | 8 | 6 |
| loop-invgen | 10 | 8 | 8 | 2 | 2 |
| loop-lit | 10 | 7 | 7 | 3 | 3 |
| nla-digbench | 10 | 0 | 0 | 10 | 10 |
| Total | 42 | 19 | 21 | 23 | 21 |

The tasks with a changed outcome were loops-crafted-1/vnew1 (cutoff to SUCCESSFUL) and loops-crafted-1/vnew2 (cutoff to SUCCESSFUL). On the 19 tasks proved by both binaries, summed wall time was 13.90 s before and 11.99 s after.

## Benchmark box

Against main at `3eaf3c735`, on 585 unreach-call tasks (all of loop-invgen,
loop-lit, loop-acceleration, loops-crafted-1, loop-zilu, loop-simple,
loop-new, loop-crafted, nla-digbench, bitvector and array-examples, plus 200
product-lines and eca-rers2012 tasks), 60 s CPU: correct answers 417 → 419.
vnew1 goes from TIMEOUT to TRUE in 0.29 s and loop-lit/bhmr2007 in 0.16 s;
no answer is lost. The 417 answers both give take 559 s before and 550 s
after. mono-crafted_14 goes from OUT OF MEMORY to TIMEOUT, unanswered
either way.

Follow-up issues: none; #1271 is resolved by this change.
