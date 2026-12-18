# Saturating float conversions, and AggressiveInstCombine again (#725)

The 2026-12-07 entry rejected AggressiveInstCombine because it turns a
bounded float clamp into `llvm.fptosi.sat.*`, which the encoder did not
support. This entry adds that support and measures the pass again.

## Adopted: `llvm.fptosi.sat` and `llvm.fptoui.sat`

The encoder now handles both intrinsics for every integer width and every
float type it supports. As LangRef says, a NaN gives 0, a value below the
minimum gives the minimum (zero when unsigned), a value above the maximum
gives the maximum, and any other value rounds toward zero. Truncation leaves
x below min exactly when x <= min - 1, and above max exactly when
x >= max + 1. The encoder rounds each bound outward to the float type, which
keeps the comparison exact (the bound becomes an infinity when it overflows
the format). In range it reuses the plain `fptosi`/`fptoui` encoding. No
overflow check is emitted, since both intrinsics are defined for every input.
Vector calls reach the encoder as scalars, because the scalarizer splits them.

The unit test `fptosi_sat` checks the encoding against a `__float128`
reference, both symbolically (native floats and fp2bv) and with constant
arguments. It covers every half, float and double at i1 and i8, signed and
unsigned. It also covers zeros, infinities, NaNs, the largest and smallest
values, and each power of two that bounds i7, i32, i33, i64 and i100 with
its neighbours, in half, float, double, x86_fp80 and fp128.

The change gains on Rust. rustc compiles every float `as` cast to these
intrinsics, so main answered UNKNOWN on `rust_float_cast_{safe,false}.rs`;
it now gives the right verdict on both. `fptosi_sat_{safe,false}.ll` cover
the scalar and vector intrinsics in IR.

## AggressiveInstCombine: still not adopted

With the encoder fixed, we ran the pass after InstCombine with
`stripUBAssumptions` on both sides. `narrow_clamp_{safe,false}.ll` kept
their verdicts, and the vereda suite and 535 imported float and narrowing
tests all passed. TruncInstCombine does narrow promoted recurrences: a
32-bit `unsigned` loop stored back to `unsigned short` or `unsigned char`
became an i16 or i8 loop.

In the Concurrency category it changed nothing. We sampled 150 tasks
deterministically, every 13th of the 2,021 unreach-call and no-data-race
tasks across `Concurrency.set`, and ran them as BenchExec runs them
(`--incremental-bmc --k-induction`, the task's data model and property
file). Each binary ran each task for 60 s, paired, with the order
alternating per task.

| | correct true | correct false | wrong | unknown | timeout | CPU (s) |
|---|---:|---:|---:|---:|---:|---:|
| main | 46 | 25 | 0 | 21 | 58 | 3,913.0 |
| with the pass | 46 | 25 | 0 | 21 | 58 | 3,895.6 |

No verdict changed. The 0.4% CPU gap is noise: we dumped the formulas of 20
of these tasks at bound 3, and all 19 that finished came out byte for byte
the same on both binaries. In those 19, the only width-sensitive operations
were 13 `bvmul` at 32 bits, on both binaries; none were `bvudiv`, `bvsdiv`,
`bvurem` or `bvsrem`. The 2026-12-07 entry found the same on Hardness and
ECA, where only one formula lost two 32-bit sorts. Because the pass gains
nothing, it stays out of the pipeline. The narrowing that matters still
needs route 2 of #725 (term-level narrowing by ranges after unrolling).

Follow-up issues: none
