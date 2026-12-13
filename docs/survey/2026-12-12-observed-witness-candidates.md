# Checking source predicates and observed header ranges for empty proofs

Issue #1176 follows the [naming study](2026-12-08-stable-loop-names.md)
and [header predicate experiment](2026-12-08-header-property-candidates.md).
The old base observations iterate over terms of existing candidates.
When the initial list is empty they supply no values. A header guard
alone says nothing about the interval of a particular variable.

## From the base walk to a conjecture

For an unreach-call witness with no initial proposals, select integer
header phis, loop-invariant inputs and initialized scalar globals that
the existing C renderer can name. Follow the loop's operands into called
functions and pointer initializers. This matters for a global updated
through a pointer in a helper. Skip a cell receiving a phi store at the
header. In the prepared IR of kinduction_puts_safe the updates from the
incoming edges have moved there. The value in memory before the store
can lag the source variable by an iteration.

At each explicit visit, including the unwinding cut, take the unsigned
interval of each selected value under that incoming edge's facts. Read
cells from a copy of the arrival's memory. Union these intervals at the
variable's own width. An unknown range contributes the full domain.
Only bit-vector bounds survive the observation. No assumption is added
to the base walk.

The second source of proposals is integer comparison with a constant,
including comparison of an unsigned remainder and a contiguous low-bit
mask. Propose both truth regions since the error edge can have either
polarity. Also consider the two residues of a parity test, which LLVM
can lower to a mask and xor without a comparison. A direct global load
in the body supplies a conjecture about the cell at the header. The
load and the cell need not agree. No inference depends on the branch
being a property check or even on it executing.

## Checking

After an ordinary induction proof succeeds, replay the step with a fresh
solver for a loop lacking proposals. A sequential step receives only its
own proposals. Entry checks precede assumptions. The normal elimination
loop removes refuted candidates and rechecks the remaining conjunction.
An inconclusive replay contributes nothing. The original program verdict
is already established. Export still requires entry and preservation
evidence, a satisfiable base arrival, source visibility and a loop keyword
at the location. Without a retained base walk there is no new annotation.

## Measurement

Recover the regression set at the original #1174 branch revision
`dff024891`. Of 128 C paths matching `kinduction`, 27 have FUTURE mode.
Run the remaining 101 with their first RUN, then request unreach-call
witnesses for the induction proofs. The SV sample takes the first 20
induction proofs in stored order from the original vereda-kind-sample
results, with the YAML data models and maximum bound three. Use the same
Clang 23 frontend and supplied main binary `d7e67cdc8` for comparison.

ESBMC 8.8.0 checks each nonempty witness in its data model with
`--validate-correctness-witness`, k-induction through bound ten,
`--no-standard-checks`, `--enable-unreachability-intrinsic` and
`--multi-property`. Count only overall SUCCESSFUL with every property
passed. The regression inputs keep their original checks, which can
differ from the unreach-call property requested for witness production.

| Sample | Induction TRUE | No initial proposals | Nonempty before → after | Annotations before → after | ESBMC confirmed before → after |
| --- | ---: | ---: | ---: | ---: | ---: |
| Regression | 36 | 20 | 13 → 15 | 13 → 16 | 12 → 14 |
| SV-Benchmarks | 20 | 14 | 5 → 7 | 13 → 19 | 5 → 7 |

Both builds give identical results on the 101 first runs, with 36 induction
proofs, two other TRUE, 31 FALSE, 31 UNKNOWN and one dump-only completion.
All 36 witness attempts and all 20 SV tasks remain induction TRUE.
The supplied main is newer than the naming study, which reported 21
regression proofs without proposals and 12 nonempty witnesses. All
previously nonempty annotations are unchanged in the paired runs.
The later #1173 study's saved 43 regression proof list also gives
43 induction proofs on both binaries, gaining the same two witnesses.

All four gains come from previously empty proposal lists.

* `kinduction_memory_safe` gains the even residue of the global x. ESBMC
  reports 2/2 invariant obligations passed. It warns about the bodyless
  `__VERIFIER_assert`. This validates parity under unreach-call without
  independently checking the original assertion.
* `kinduction_callee_slot_safe` gains u in [0,100] and w in [0,101].
  Including the initial zero of w matters. ESBMC reports 3/3 passed.
* `conflict_branch3` gains x in [1,2] from the pre-loop guard. Neither
  singleton is invariant. ESBMC reports 3/3 passed.
* `hardness_operatoramount_amount10_file-159` gains five byte ranges.
  Three have upper bound 254 and two have upper bound 1, all starting
  at zero. ESBMC reports 3/3 passed.

The one nonempty UNKNOWN on both builds is
`kinduction_nested_bounded_callee_safe`. Its existing outer bound does
not suffice for the callee checks. Eleven lock tasks still reset their
locks in the body. The visible inputs admit both zero and nonzero on
entry, refuting both proposed regions. Other gaps include pointers and
source state erased by LLVM. For example, `witness_kinduction_safe`
has a poison debug value and a constant false error branch in the
prepared loop. There is no surviving scalar to check there.

## Regressions

The parity fixture observes [0,2] at bound one. The next update leaves
that interval, while parity survives. The interval fixture starts at
eight and replaces the global through a pointer with a value in [0,7].
The body comparison fails at entry and its inverse fails on return.
The checked hull [0,8] covers both. The twins change the increment to
one or the allowed maximum to six, respectively. Both widths give
SUCCESSFUL with empty witnesses on main and checked annotations after
the change. Both twins stay FAILED. ESBMC confirms all four positive
witnesses with 4/4 checks each. Clang ASan and UBSan executions return
normally on the safe examples and reach the error stub on both twins
at both widths. ILP32 binaries ran under qemu-i386.

Both CTest halves together cover 5,461 tests. After resuming incomplete
batches and rerunning the two sanitizer tests and the configuration
harness, 5,453 passed, eight skipped and none failed.

Follow-up issues: Preserve source state across eliminated recurrences and sunk stores, express pointer and body-reset predicates, and strengthen the bounded callee witness.
