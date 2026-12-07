# libm models: caller rounding for acosf, cbrtf and fdim (#920)

`roundInCurrentMode` (`src/ir/load.cpp`) turns the program's rounded
operations into constrained intrinsics when it calls `fesetround`, but it
runs before `linkModels`, so the models' own arithmetic rounds to nearest.
#951 fixed `logf` with a model-local `FENV_ACCESS ON`. Native glibc 2.42
shows the rest is not uniform: double sin, cos, atan and atan2 give the
nearest result in every mode, while most float transcendental functions
depend on the caller's mode. A blanket change in the loader would be wrong.

## The change

`acosf` and `cbrtf` keep their double kernels and narrow the result through
a `noinline` helper with `FENV_ACCESS ON`: one dynamically rounded
double-to-float conversion. `fdim`'s subtraction is compiled under
`FENV_ACCESS ON`. Nothing else in the models changes.

## Evidence

A native oracle ran each float and double libm function in all four
rounding modes on 11 boundary inputs and 4,096 random bit patterns, under
ASan and UBSan, natively on x86-64 and on i386 (no emulation). Model
mismatches against glibc, nearest/downward/upward/toward zero:

| Function | Reference | main | this change |
|---|---|---|---|
| acosf | x86-64 and i386 | 0/1856/215/1856 | 0/0/0/0 |
| cbrtf | x86-64 | 0/2062/2016/2047 | 0/0/0/0 |
| cbrtf | i386 | 27/2071/2010/2079 | 27/31/30/32 |
| fdim | x86-64 and i386 | 0/993/0/993 | 0/0/0/0 |

i386 glibc's `cbrtf` differs from the x86-64 one on about 30 of the 4,107
inputs in every mode, nearest included (in downward mode it gives
`cbrtf(1.0f)` as 0x3f7fffff). The model follows x86-64 at both widths, so
those differences predate this change; six expected values in
`cbrtf_caller_rounding_safe.c` at `-m32` are among them.

Exhaustive native sweeps found no difference for acosf over every float of
magnitude in [2^-26, 1] and for cbrtf over [1, 8] in directed modes. They
did find two nearest-mode errors in the existing acosf kernel (inputs
0x328885a3 and 0x39826222), which main has too.

On the 1,082 reachability tasks in floats-cdfpl, floats-esbmc-regression,
float-benchs and neural-networks (10 s, two runs per binary in opposite
orders), no task changed verdict, and CPU was equal (17,557 s on both). The
default-rounding tasks that call these functions get byte-identical solver
formulas.

## Rejected

Narrowing only the final conversion of expf, expm1f, log1pf and hypotf
does not work: their nearest double kernels already lose the small-input
and overflow cases (upward `expm1f` of the smallest subnormal needs two
units, the narrowed kernel gives one; downward `expf(FLT_MAX)` stays
infinity). They need their own kernel work.

Remaining under #920: those kernels, the double directed kernels, the
existing nearest acosf and sinf/cosf differences, i386 glibc's cbrtf,
constrained `minnum`/`maxnum` (unsupported in the encoder), and the libm
functions with no model.
