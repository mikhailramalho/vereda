# Keep subtraction primitive when sharing float expressions

PR #1474 expands native FP subtraction into addition of a negation and
recovers FP choices from recorded bit round-trips. Read together with the
original float-miter survey, the two changes explain the lib_sin_false
benchmark regression.

## Baseline and measurement

Measurements use LLVM 23.1.6, Camada 0.27, Bitwuzla 0.11.1 and the test's
--multi-property flags, with a 60-second limit. Main is the PR's merge base
4efb5fc4; the PR head is a8c2588c. The timings are guides, not benchmark-box
results.

The normal execution fails both assertions at bound 1, so only bound 1 is
reached. SMT dumps use --dump-smt-only --max-k-step 1; the main dump also
checked with --dump-smt-too has the same query structure. Each copied
binary was given the matching model bitcode beside it. Preliminary copied
binary runs that warned of missing sin/cos bodies were discarded.

## Mechanism and ablation

Scratch copies of encoder.cpp separately remove the choice round-trip
fold or restore the three original mkFPSub call sites. They were compiled
with the same flags and linked against the same remaining PR objects.

| Bound 1 variant | SMT bytes | Distinct operation nodes | FP add | FP sub | FP neg | FP mul |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Supplied main | 16520 | 312 | 26 | 26 | 3 | 49 |
| Original PR | 16753 | 333 | 52 | 0 | 25 | 49 |
| PR without choice fold | 16934 | 334 | 52 | 0 | 25 | 49 |
| PR without subtraction expansion | 16339 | 311 | 26 | 26 | 3 | 49 |
| Final fix | 16339 | 311 | 26 | 26 | 3 | 49 |

Distinct operation nodes are counted after resolving define-const and let
aliases and interning equal operator/child tuples reachable from asserted
queries. Literals and symbols are excluded. Text occurrence counts alone
are misleading: the PR dump prints 53 multiplications, but only 49 are
distinct, exactly as on main.

Eager FP subtraction expansion introduces 22 distinct negation nodes into
the range reduction and polynomial kernels. The arithmetic is equivalent,
but its representation is larger and changes the solver's FP representation and
search problem. This is an expression-expansion regression, not extra
loop bounds, extra multiplications, or a verdict difference. The choice
fold independently removes one operation node and 181 dump bytes.

The subtraction-only revert measured 7.536 s wall, 0.011 s walk, 13.619 s
solve and 324 MB peak. The choice-only revert measured 18.187 s wall,
0.003 s walk, 36.078 s solve and 347 MB peak. Both fail both assertions.
An initial attempted scratch link was overwritten by Ninja recompiling
the tracked source; its measurement was discarded and the scratch compile
and archive/link commands were subsequently run directly.

## Fix

Encoder::fpBinary uses two exact, construction-time normal forms. A
constant subtrahend is negated as an APFloat value and the result is an
addition, sharing subtraction by a constant with addition of its negative
without creating a solver negation. A symbolic subtrahend stays primitive;
a recorded unary negation on the right toggles addition/subtraction and
is removed. Thus explicit x+(-y) shares x-y without expanding all symbolic
subtractions. Ordinary and
constrained arithmetic, atomic arithmetic, and modf now use that builder,
with the original rounding mode preserved. The FP choice fold remains.

These are exact IEEE value identities in all five rounding modes, including
signed zero, infinities and native FP's single NaN. BV arithmetic bypasses
the fold, preserving its observable NaN sign/payload convention. No timing,
input-name, bound, or solver-result heuristics select the representation.

The miter keeps its symbolic small-format equivalence checks and the
arbitrary-bit choice test, and now checks primitive subtraction plus
sharing with unary negation and signed constants in binary32/64, under
all five rounding modes. The changed structural expectation for symbolic operands is subtraction,
rather than the expansion that caused the regression. Constants still use
the PR's addition form, with their negation folded before solver construction.
The C regression now explicitly names unreach-call.prp for reach_error.
Its native ASan/UBSan harness supplies all builtins and runs one million
finite pairs successfully; LeakSanitizer process inspection is disabled.

An intermediate reverse fold also converted additions of negative constants
into subtractions. Although it had only 311 operation nodes and 16282 bytes,
it changed ten existing additions in the math polynomials into subtractions
and took 16.573, 16.323 and 16.275 s wall (31.893, 31.449 and 31.327 s solve;
335, 329 and 329 MB). It was rejected. This demonstrates that graph size
alone does not determine solver cost; preserving existing primitive
polynomial operations matters too. The final constant-value fold preserves
those operations while still sharing the PR's miter expressions.

## Final measurements

| Variant | Run | Wall s | Walk s | Solve s | Peak MB | Verdict |
| --- | ---: | ---: | ---: | ---: | ---: | --- |
| main | 1 | 6.192 | 0.009 | 11.050 | 319 | FAILED (both assertions) |
| main | 2 | 5.857 | 0.003 | 10.453 | 320 | FAILED (both assertions) |
| main | 3 | 6.543 | 0.003 | 11.654 | 319 | FAILED (both assertions) |
| final | 1 | 6.659 | 0.003 | 12.050 | 327 | FAILED (both assertions) |
| final | 2 | 6.532 | 0.003 | 11.799 | 328 | FAILED (both assertions) |
| final | 3 | 6.468 | 0.003 | 11.691 | 323 | FAILED (both assertions) |
| pr-clean | 1 | 18.737 | 0.006 | 36.136 | 348 | FAILED (both assertions) |
| pr-clean | 2 | 18.573 | 0.008 | 35.797 | 343 | FAILED (both assertions) |
| pr-clean | 3 | 20.368 | 0.006 | 39.417 | 343 | FAILED (both assertions) |

Arithmetic means: main: wall 6.197, walk 0.005, solve 11.052, peak 319.333; pr-clean: wall 19.226, walk 0.007, solve 37.117, peak 344.667; final: wall 6.553, walk 0.003, solve 11.847, peak 326.000.

The final dump is byte-identical to the subtraction-expansion ablation.
Final mean wall is 5.7% above the supplied main, rather than the original
PR's roughly threefold slowdown; peak memory is close to main.

## Final validation

- Focused float_miter and float_step_property: 100% tests passed,
  0 failed out of 2.
- Functionizing file-104, ILP32, unreach-call.prp, incremental BMC and
  k-induction: original PR and final both prove at bound 1. Wall is 0.72
  versus 0.87 seconds; inductive solve 0.310 versus 0.305 seconds;
  peak 94 versus 93 MB. No hardness sweep was run.
- Native clang ASan/UBSan regression harness: exit 0 for one million
  finite input pairs, with every builtin and reach_error defined.
- Odd ctest half: 100% tests passed, 0 tests failed out of 2082;
  total real time 150.17 seconds, three skipped.
- Even ctest half: 100% tests passed, 0 tests failed out of 2081;
  total real time 210.43 seconds, two skipped.
- Both ctest halves exit zero, each under a 295-second kill timeout,
  with ten ctest workers and the requested CPU affinity.
- Build and git diff --check pass. No benchmark-box or CI run was made;
  the newer local origin/main revision was not rebuilt. The original C++
  miter's prior pass comes from the original survey; the final updated
  structural and equivalence test was run locally.

Follow-up issues: none new; the wrapper tasks and the integer-only functionizing task remain tracked by #1382.

The float follow-up isolates the remaining regression to the choice round-trip
fold: disabling only constant-subtrahend negation does not help, and disabling
unary-negation cancellation leaves a byte-identical SMT dump. Removing the
choice fold preserves the bit-level choice under its FP conversion; sinf's
query grows from 260 to 261 distinct operations but becomes much easier.
Two quiet runs average main/unchanged/fixed bench solve times of
11.353/39.619/11.136 s, wall times of 5.820/19.955/5.705 s, and peaks of
193/418/193 MB. Fixed sin has a byte-identical dump to main and averages
8.000 versus 7.998 s bench solve; tanhf/atanhf and all three safe variants
also remain within 20% of main with unchanged verdicts. The constant and unary
arithmetic folds remain, the miter retains its symbolic equivalence checks
with the preserved choice representation, and float_step_property still proves
at bound 1 after correcting its RUN line to select unreach-call.prp explicitly. The native
ASan/UBSan harness passes one million finite input pairs.
