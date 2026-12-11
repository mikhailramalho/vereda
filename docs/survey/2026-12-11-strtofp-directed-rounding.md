# strtofp rounding-mode exact-path guard

For PR #1360 and issue #1125, the linked C models are compiled without dynamic floating-point rounding.
Their ordinary multiply/divide operations therefore round to nearest even
when the program sets another mode. Computing a positive magnitude and
negating afterward also reverses the direction required for negative inputs.
Hexadecimal multiplication can overflow to infinity where a directed glibc
conversion returns the largest finite value and sets ERANGE.

The exact arithmetic path now requires `fegetround() == FE_TONEAREST`.
All other modes use the existing bounded nondeterministic fallback. This is
one extra condition shared by strtof, strtod and strtold and their internal
wrappers. A precise directed implementation would need rounding-aware
operations, sign handling before rounding, and overflow endpoint handling;
that is unnecessary for this small soundness repair. Nearest behavior stays
on the existing path.

## Rounding-mode visibility

`models/fenv.c` defines a single `__vereda_rounding` global, writes it in
fesetround, and reads it in fegetround. `src/ir/load.cpp` links needed model
bodies after the program passes using LinkOnlyNeeded; both functions and the
new guard consequently share this global. `src/walker/walker.cpp` reads the
same global for constrained intrinsics with dynamic rounding. The program
front end enables those intrinsics when it detects fesetround, but this does
not change the separately compiled models' ordinary arithmetic.
Every new case checks fesetround and fegetround, and the before/after
counterexamples show the guard inside the conversion observes that mode.

## Fallback contract

The fallback chooses a nonnegative magnitude and applies the parsed sign
at the end. Its bounds permit both neighboring directed results. For the
decimal normal inputs tested here they require a nonzero normal finite value
and preserve errno. Hexadecimal range bounds only exclude infinity when
the input is provably finite: a leading digit can occupy one to four bits,
so the upper bound uses order + 4. These overflow subjects do not satisfy
that bound. The choice consequently includes both infinity and MAX.
For non-nearest modes, the existing MAX endpoint condition allows ERANGE;
it is evaluated on the magnitude, so negative MAX is also reachable after
negation. The tests require simultaneous reachability of glibc's value and
errno for all three formats, including both signs in every mode. No fallback
constraint needed changing.

## Regression evidence

There are 32 test sources sharing one header, each run at both pointer
widths: 64 checks. Safe twins check end-pointer, mode, sign, finite decimal
results, and errno bounds; failing twins exclude the actual glibc result.
They intentionally do not assert exact directed equality as a safe property
of an approximate model. Positive 0.1 tests mode handling; negative inputs
test sign handling; hex subjects test overflow. Negative downward uses
-0.3 because nearest double rounding of -0.1 already agrees with downward.
Nearest-mode cases are controls. Overflow covers both signs in all modes,
including infinity in the modes directed away from finite range.
The four loose reproducers were replaced by these proper regression tests.

Before the guard, nine failing sources produce wrong SUCCESSFUL verdicts
at both widths (18 checks). All 64 checks pass after the guard.
Native clang ASan+UBSan builds succeed for every source at both widths.
All 64-bit executions match expectations with leak detection disabled
(the tracing environment prevents LeakSanitizer). Native i386 execution is
blocked with SIGSYS; supplementary qemu-i386 runs of the same sanitized
32-bit binaries all match glibc expectations.

The requested suite shards also pass: 2,132 tests in 96.04 seconds
and 2,131 tests in 129.47 seconds, both with zero failures. Three tests are
skipped in the first shard and two in the second. The final focused rerun
after strengthening the negative-downward case passes all 64 checks.

## Nonstring timing

Three ctest runs per configuration, using REGRESS_STATS wall seconds and
reported verifier peak MB, with both tests passing in each run:

| Width | Configuration | Run 1 time / peak | Run 2 time / peak | Run 3 time / peak |
| --- | --- | --- | --- | --- |
| 32 | before | 4.633 s / 144 MB | 5.085 s / 142 MB | 4.934 s / 139 MB |
| 32 | after | 3.730 s / 147 MB | 3.479 s / 146 MB | 3.431 s / 146 MB |
| 64 | before | 1.874 s / 117 MB | 2.076 s / 114 MB | 3.529 s / 114 MB |
| 64 | after | 1.723 s / 117 MB | 1.673 s / 117 MB | 1.623 s / 117 MB |

These local times are guides; they do not establish a benchmark improvement.

Follow-up issues: none.
