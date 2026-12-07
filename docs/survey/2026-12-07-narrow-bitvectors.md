# Narrower bit-vectors before the walk (#725)

#725 asked whether the IR the walker encodes could use narrower integer
widths, so that the solver gets smaller bit-vectors: a loop that
accumulates in 32 bits and returns `unsigned short` keeps its i32
multiply, add and phi on main.

## AggressiveInstCombine: rejected

Its TruncInstCombine narrows that loop to i16 exactly (unsigned arithmetic
is modular, C17 6.2.5p9 and 6.3.1.3p2, and the pass checks every use of the
narrowed graph). But it also turns a bounded float clamp into
`llvm.fptosi.sat.i8.f32`, which the encoder does not support, so two
supported verdicts (`narrow_clamp_{safe,false}.ll`) become UNKNOWN. Running
BDCE after it does not undo that. It can be tried again once the encoder
handles `fptosi.sat` (NaN, infinities, saturation).

## Adopted: BDCE between strips, and clean constant expressions

BDCE now runs after InstCombine, with `stripUBAssumptions` before and after
it, as around every combining pass. It removes bits nothing demands: a
sign extension whose high bits no use reads becomes a zero extension
(`narrow_demanded_{safe,false}.c`).

Checking the prepared IR exposed a gap in `stripUBAssumptions`: it removes
`inbounds`, `nuw` and `nsw` from GEP and arithmetic instructions, but not
from constant expressions, so a constant GEP into a global
(`hardness_wrappers_wrapper_ap_file-19` had six) kept promises InstCombine
and BDCE's known-bits analysis may use. `stripConstantUBAssumptions` now
rebuilds every constant expression without them, in global initializers,
instruction operands and debug records. It builds the clean graph from the
leaves up before changing any use: replacing one child at a time let LLVM
fold its parents with their old flags, and that first version was dropped.
`narrow_constant_flags_{safe,false}.c` cover shared constant GEPs in
initializers and operands, including a one-past write. No verdict on main
was found to depend on the gap.

## Measurements

On 85 tasks (40 each sampled evenly from hardness and eca-rers2012, plus
32_floppy, github_10063_heap, 11_cars, lib_expf_false and lib_sinf_false),
8 s, two runs per binary in opposite orders: no verdict changed and CPU was
equal (1,262.3 s on both). Prepared IR keeps the same check calls and debug
coverage on all 96 pairs, and has no poison-generating flag left. The width
gain is small: at bound 3 one hardness formula goes from 944 to 943 lines
(two 32-bit sorts become 16-bit); the other formulas are unchanged.
`narrow_overflow_{safe,false}.c` confirm full-width overflow checks are
kept.

Not built: route 2 of #725, narrowing by ranges in the term builder.
