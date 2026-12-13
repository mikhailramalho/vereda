# Which empty witnesses need erased state? (#1181)

A parity invariant changes the validator's answer on two source examples.
The eleven lock tasks already pass its reachability check with empty
witnesses. Keep the production pipeline unchanged pending the requested
validator cost study on the benchmark machine. These experiments test
proof obligations and validator outcomes only.

## Where the value goes

I replayed the scalar example with Clang and opt 23 at ILP32. With the
front end's LLVM passes disabled, running mem2reg and SROA gives a header
phi with incoming 0 and x + 2, and a remainder by 2 feeding the assertion.
Adding just the first InstCombine from src/ir/load.cpp removes the phi and
passes 1 to __VERIFIER_assert. No need to run BDCE to lose the recurrence.
The nondeterministic continuation keeps the loop alive.

The [earlier study](2026-12-08-header-property-candidates.md) predates
Candidates::BaseVisit. Walk::candidates now saves guards and selected
values from first and latest arrivals, plus concrete constants on an
unguarded visit. It iterates the existing candidates' terms, taking header
phis and global loads. The driver can refute extra proposals with these
observations and stops recording after the retry. This cannot capture x
once its phi is gone. Even before folding, the unsigned interval hull of
all even 32-bit values contains 1. Recording exact minima and maxima would
still lose the property.

## Validator experiment

I used ESBMC 8.8.0 with --validate-correctness-witness --witness,
--enable-unreachability-intrinsic, --no-standard-checks, --multi-property
and --k-induction --max-k-step 10, matching the data model and entry
(--function for walk and foo). I read the property report as well as the
verdict. ESBMC returns exit status zero even for UNKNOWN.

For three empty witnesses I replaced only the empty content in scratch
copies with one loop_invariant at the while keyword, in c_expression
format. These are experimental inputs to the validator. Vereda emitted
neither parity predicate.

| ILP32 input | Empty | x % 2u == 0u | x % 2u == 1u |
| --- | --- | --- | --- |
| kinduction_scalar_safe | no assertion checked | 2 invariant checks pass | entry fails |
| kinduction_unreach_safe | reach_error UNKNOWN | 4/4 pass | entry fails |
| witness_kinduction_safe | reach_error UNKNOWN | 4/4 pass | entry fails |

On the first row ESBMC warns that __VERIFIER_assert has no body.
The other rows exercise actual reach_error calls. Both even witnesses
pass initiation, preservation and both reachability checks. ESBMC reports
induction at k = 2 but also warns that unwinding was cut short with
unwinding checks disabled. The lock runs carry the same warning. Treat
these as validator outcomes, without inferring unbounded validity from
the SUCCESSFUL banner.

I checked the scalar argument independently with Boolector. Let E(x)
mean that bit zero of x is clear. The three separate 32-bit bit-vector
queries below are UNSAT, including wraparound.

* !E(0)
* E(x) && !E(x + 2)
* E(x) && x % 2u != 0

Negating the odd predicate at entry is SAT. Replacing 2 by 1 in the
update makes the preservation counterexample SAT. These queries cover
every entry and backedge of this particular source loop. No induction
hypothesis about reach_error is needed.

In test_locks_5 the first header can have uninitialized lock locals.
Each continuing iteration clears each lock, sets it on a nonzero request
and checks it under that same condition before release. At the check,
the reset and assignment cut off dependence on the old lock. Reading it
at entry to assert a header equality would introduce an invalid read.
The regression pair makes this distinction observable with an initialized
lock. A request followed by no request reaches the error only when the
reset is missing. The safe program can actually revisit its header with
locked equal to 1.

## Design for a separately checked source predicate

1. Before the first InstCombine, after promotion, identify an unsigned
   local with a complete debug assignment to a header phi. Require a
   unique source loop, lexical visibility at its keyword, exact type and
   width, and an initialized value on every incoming edge. Decline
   fragments, shadowing, escapes, ambiguous inlining and poison or undef.
2. For the additive case, derive a proposed congruence modulo a power of
   two from the common low zero bits of all constant increments. Use the
   entry residue. Check each outside edge establishes it and each latch
   preserves it for an arbitrary value in that class. Use original-width
   modular arithmetic, including overflow. Reject missing edges, unknown
   updates and inconclusive checks. A source name or an observed value
   alone supplies no proof.
3. Retain a value-independent record of the discharged obligations and
   the source location, type and expression. Require an unambiguous
   mapping to a surviving loop with a reachable base visit. Recheck the
   source scope and the emitted C expression's promotions and signedness.
   Emit only after the ordinary proof succeeds. Never pass these records
   back as assumptions. A raw LLVM Value pointer into the old module or
   a line-number match alone cannot carry this evidence.
4. For surviving scalars outside the current term list, a separate range
   producer could collect guarded arrivals while their base solver lives.
   Derive extrema by bit-vector satisfiability under each feasible guard,
   preserving signedness and treating unknown as no proposal. Check the
   resulting proposal at all entries and through the existing inductive
   step before export. A finite prefix supplies no bound on later visits.
   For body resets, a predicate at the check would instead need a
   supported source location and a proof over every reaching write,
   alias, lifetime and initialized byte. Do not move it to the header.

## Reproduction and checks

I reconstructed the subset from revision a23299dec. Take the 101 C files
with kinduction in their test name after excluding Needs and FUTURE,
using that revision's sources and the first RUN of each. Take the first
20 TRUE entries reporting induction in the stored vereda-kind-sample
results, in file order, with the task data model, unreach-call and
--max-k-step 3. For induction successes request a witness with
--property unreach-call, retaining other flags. Compare the supplied main
(d7e67cdc8) and worktree (4a4a4d8ea) using the same front end.

| Sample, identical on both builds | Induction TRUE | Other TRUE | FAILED | UNKNOWN | Dump only | Nonempty / induction |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Subset | 36 | 2 | 31 | 31 | 1 | 13/36 |
| SV-Benchmarks | 20 | 0 | 0 | 0 | 0 | 5/20 |

The subset differs from the December 8 report by one more nonempty
witness and one more complete unwinding in place of UNKNOWN. The two
builds here agree on all verdicts and all 56 YAML task records and
content lists. Validator runs use one copy per empty witness.

* Of 23 empty subset witnesses, five give UNKNOWN. Besides the two
  reach_error parity examples these are kinduction_nested_bounded_safe,
  kinduction_puts_safe and kinduction_fputs_safe. Of 18 SUCCESSFUL
  banners only kinduction_callee_slot_safe lists a passed reach_error
  property. The rest lack a reported property result.
* All 15 empty SV witnesses give SUCCESSFUL. Fourteen report a passed
  reach_error claim, including all eleven locks. The longjmp example
  reports only a jump-buffer check. Counting every banner as a
  confirmation would overstate the evidence.

Prepared ILP32 IR confirms the scalar assertion argument is 1 and the
kinduction_unreach_safe error branch condition is false. The new
kinduction_lock_reset_safe has no header phi for locked. Its failing
twin has both a header phi and a merge phi. Both builds prove the safe
case at k = 1 with empty content and return FAILED with a violation
sequence on the twin, at ILP32 and LP64. Clang 21 ASan and UBSan runs
with three nonzero choices followed by zeros return normally and abort
respectively. The host rejects ILP32 execution with SIGSYS, so qemu-i386
ran the same sanitized 32-bit binaries.

Follow-up issues: Measure validator cost on empty witnesses on the benchmark machine, prioritize checked pre-InstCombine congruences if warranted, and investigate the three remaining inconclusive subset validations.
