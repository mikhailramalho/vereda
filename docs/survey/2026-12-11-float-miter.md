# Share float expressions in hardness functionizing tasks (#1429)

Base: origin/main, 4efb5fc4. Worktree fix/1429-float-miter; no changes from
the unmerged #1458 pointer-offset fold were used. All local commands ran
on CPUs 40–59, as requested for this task. These timings include contention
and are guides for the benchmark-machine run, not performance claims.

## Ablation before implementation

Dumped hardness_codemodifications_functionizing_file-104.i with its ILP32
data model, unreach-call.prp, --incremental-bmc --k-induction
--max-k-step 1 --dump-smt-only. The step-k1.smt2 contains:

```smt2
; @def40 is ite(@def39, x, y).
(fp.sub RNE @def40 ((_ to_fp 8 24) #b01000011100000000011001100110011))
; In property(), the same input is reconstructed through its stored bits.
(fp.add RNE ((_ to_fp 8 24) (ite @def39 @def32 @def33))
            ((_ to_fp 8 24) #b11000011100000000011001100110011))
```

There is a second copy for the next transition, and another round-trip
mismatch in the double-precision comparison. Thus subtraction is not the
only difference: the first operands are not syntactically shared either.

The unmodified task times out at 60 seconds. An experimental fold of the
bit-choice round-trip alone proves the task at k=1: base solve 0.156 s,
inductive solve 0.263 s, verifier total 0.450 s. The subtraction-only
experiment instead times out at 60 seconds, in the base solve. The original
hypothesis was incomplete: restoring the shared FP choice is essential for
this example. Both folds remove these alternate expressions without adding
assumptions or depending on solver time.

## Exactness and implementation

Terms::fpSubtract builds native subtraction as addition of the negated
second operand. IEEE 754 defines this identity in every rounding mode,
including signed-zero results; negation is exact. All three encoder sites
that previously built subtraction use the helper: ordinary/constrained
arithmetic, atomic subtraction, and modf's fractional part.

There is an important representation boundary. Native FP has one NaN value.
The BV encoding exposes NaN payload and sign bits. A symbolic test found
that replacing BV subtraction with addition of a NaN-preserving negation
does not preserve Camada's current BV subtraction convention. The helper
therefore leaves BV subtraction unchanged. This avoids changing existing
bit-level semantics while canonicalizing the native operations involved
in these tasks.

Encoder::fromBits recognizes a choice whose two arms both have recorded
bitsFloat round-trips, and returns the corresponding FP choice. Conversion
distributes over ite. Converting bits(a) back to native FP gives a even
when a is NaN: every NaN encoding maps to the single native NaN value.
This does not claim to recover a NaN's original payload bits, nor does it
fold the reverse bits(to_fp(b)) direction. BV floats bypass this code and
keep their exact bits. The fold uses the encoder's existing provenance map
and makes no general recursive distribution mechanism.

## Tests and measurements

The C++ float_miter test checks the subtraction form and symbolic
equivalence in all five rounding modes, using native binary16 and a small
BV format; binary32/64 checks cover the form and zeros, infinities and
signed signalling NaNs. The BV checks also require the original operation
to stay unchanged. Symbolic binary32/64 bit choices test the round-trip
fold with arbitrary inputs, including all NaN payloads, in native and BV
encoding modes.

float_step_property.c uses defined verifier builtins and reach_error under
the property file. It proves the step/property shape by k-induction at
bound 1 both before and after the change. A native harness supplies one
million deterministic finite input pairs and defines every builtin and
reach_error; clang's ASan/UBSan run exits zero. Leak detection was disabled
because this sandbox prevents LeakSanitizer's process inspection.

Measured all 72 tasks before and after, with unreach-call.prp,
--incremental-bmc --k-induction, a 60 s timeout per task, and at most ten
measurement workers. Each YAML data model was read independently (all 72
are ILP32). Before: 36 SUCCESSFUL, 36 timeouts. After: 44 SUCCESSFUL,
28 timeouts. All 36 prior proofs remain proofs. The eight changed verdicts
are functionizing files 104, 43, 121, 60, 90, 126, 62 and 88, each changing
from timeout to SUCCESSFUL. Every conclusive answer agrees with its YAML;
there are no FAILED verdicts or unexpected errors.

Nine of the ten functionizing tasks are now proved, in 0.53–9.66 s wall
time including compilation. File-76 was already proved before. File-86
still times out; its dumped step contains no floating-point operations,
so it is a different cause, outside these folds. The remaining 27 timeouts
are wrapper tasks. No pointer-offset cancellation from #1458 was included.

Final validation:

```text
vereda odd:  100% tests passed, 0 tests failed out of 2082
             Total Test time (real) = 93.45 sec; 3 skipped
vereda even: 100% tests passed, 0 tests failed out of 2081
             Total Test time (real) = 84.27 sec; 2 skipped
float suites: 100% tests passed, 0 tests failed out of 191
              Total Test time (real) = 22.68 sec; 20 skipped
focused final: 100% tests passed, 0 tests failed out of 2
```

The first odd-shard run and an intermediate benchmark overlapped a relink
and hit executable-permission errors. They were discarded and rerun. The
measurements below use a fixed final binary copy; the odd-shard result
above is the clean final rerun. Final focused tests also include an explicit
FPAdd node-kind assertion, so backend simplification of an unchanged
FPSub cannot satisfy the structural regression check.

Per-task wall seconds, including compilation; P means proved, T means the
60 s timeout expired. Names are under hardness/, with the common hardness_
prefix and .yml suffix omitted.

| Task | Before | After |
| --- | ---: | ---: |
| kloop_50_1loop_file-8 | P 1.32 | P 5.48 |
| kloop_100_1loop_file-66 | P 2.44 | P 9.03 |
| wrappers_wrapper_sp_file-69 | T 60.01 | T 60.01 |
| wrappers_wrapper_sp_file-163 | T 60.01 | T 60.01 |
| wrappers_wrapper_sp_file-150 | T 60.01 | T 60.01 |
| wrappers_wrapper_sp_file-21 | T 60.01 | T 60.01 |
| wrappers_wrapper_sp_file-146 | T 60.01 | T 60.01 |
| wrappers_wrapper_sp_file-131 | T 60.01 | T 60.02 |
| wrappers_wrapper_ap_file-69 | T 60.01 | T 60.01 |
| codemodifications_steplocals_file-76 | P 4.39 | P 9.99 |
| wrappers_wrapper_sp_file-198 | T 60.01 | T 60.01 |
| codemodifications_functionizing_file-76 | P 7.47 | P 9.66 |
| codemodifications_functionizing_file-86 | T 60.01 | T 60.01 |
| codemodifications_normal_file-76 | P 3.60 | P 4.89 |
| wrappers_wrapper_sp_file-110 | T 60.01 | T 60.01 |
| kloop_50_while_file-76 | P 1.68 | P 1.13 |
| fillercode_normal_file-76 | P 1.72 | P 1.13 |
| wrappers_wrapper_sp_file-184 | T 60.00 | T 60.01 |
| wrappers_wrapper_s_file-44 | T 60.01 | T 60.01 |
| fillercode_filler_pe_co_file-76 | P 2.70 | P 2.19 |
| wrappers_wrapper_sp_file-120 | T 60.01 | T 60.01 |
| wrappers_wrapper_sp_file-199 | T 60.01 | T 60.01 |
| operatoramount_amount50_file-76 | P 1.59 | P 1.12 |
| wrappers_wrapper_sp_file-148 | T 60.01 | T 60.01 |
| fillercode_filler_ps_cn_file-76 | P 2.25 | P 2.50 |
| fillercode_filler_pr_co_file-76 | P 1.87 | P 2.15 |
| fillercode_filler_ps_co_file-76 | P 1.85 | P 2.12 |
| fillercode_filler_pr_cn_file-76 | P 1.83 | P 2.14 |
| fillercode_filler_ps_ci_file-76 | P 1.30 | P 1.23 |
| fillercode_filler_pe_cn_file-76 | P 1.86 | P 2.42 |
| fillercode_filler_pr_ci_file-76 | P 1.31 | P 1.30 |
| codemodifications_dependencies_file-76 | P 1.11 | P 1.08 |
| wrappers_wrapper_sp_file-176 | P 1.38 | P 1.34 |
| wrappers_wrapper_sp_file-164 | P 31.77 | P 47.88 |
| wrappers_wrapper_sp_file-135 | T 60.01 | T 60.01 |
| wrappers_wrapper_sp_file-44 | T 60.01 | T 60.01 |
| codemodifications_functionizing_file-104 | T 60.01 | P 0.53 |
| wrappers_wrapper_sp_file-179 | T 60.01 | T 60.01 |
| wrappers_wrapper_sp_file-4 | T 60.01 | T 60.01 |
| codemodifications_functionizing_file-43 | T 60.01 | P 1.28 |
| wrappers_wrapper_ap_file-148 | T 60.00 | T 60.01 |
| wrappers_wrapper_sp_file-72 | T 60.01 | T 60.01 |
| codemodifications_functionizing_file-121 | T 60.01 | P 6.08 |
| fillercode_filler_pe_ci_file-76 | P 1.35 | P 1.81 |
| wrappers_wrapper_ap_file-163 | T 60.01 | T 60.01 |
| wrappers_wrapper_sp_file-31 | P 1.78 | P 2.30 |
| fillercode_filler_pr_cn_file-8 | P 1.17 | P 2.32 |
| fillercode_filler_pe_cn_file-8 | P 1.38 | P 1.65 |
| fillercode_filler_pr_co_file-8 | P 1.33 | P 1.76 |
| fillercode_filler_pe_co_file-8 | P 1.30 | P 2.41 |
| operatoramount_amount50_file-8 | P 1.01 | P 1.54 |
| fillercode_filler_ps_cn_file-8 | P 1.23 | P 2.21 |
| codemodifications_dependencies_file-8 | P 1.01 | P 1.43 |
| codemodifications_functionizing_file-60 | T 60.01 | P 1.80 |
| fillercode_normal_file-8 | P 1.01 | P 1.29 |
| wrappers_wrapper_sp_file-50 | T 60.01 | T 60.01 |
| fillercode_filler_ps_co_file-8 | P 1.28 | P 2.00 |
| fillercode_filler_pe_ci_file-8 | P 1.70 | P 1.95 |
| fillercode_filler_ps_ci_file-8 | P 1.61 | P 2.16 |
| fillercode_filler_pr_ci_file-8 | P 1.72 | P 4.53 |
| operatoramount_amount100_file-66 | P 6.83 | P 8.52 |
| kloop_50_while_file-8 | P 1.03 | P 1.36 |
| codemodifications_functionizing_file-90 | T 60.01 | P 1.08 |
| codemodifications_functionizing_file-126 | T 60.01 | P 4.89 |
| wrappers_wrapper_ap_file-131 | T 60.01 | T 60.01 |
| wrappers_wrapper_ap_file-4 | T 60.01 | T 60.01 |
| codemodifications_functionizing_file-62 | T 60.01 | P 4.21 |
| wrappers_wrapper_ap_file-63 | T 60.00 | T 60.01 |
| codemodifications_functionizing_file-88 | T 60.00 | P 4.70 |
| kloop_100_while_file-66 | P 6.28 | P 9.06 |
| wrappers_wrapper_ap_file-123 | T 60.01 | T 60.01 |
| wrappers_wrapper_ap_file-110 | T 60.01 | T 60.01 |


Follow-up issues: #1382 stays open for the 27 wrapper tasks and the integer-only file-86.
