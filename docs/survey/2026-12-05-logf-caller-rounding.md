# Caller rounding for logf

The public `logf` model now rounds its double approximation to float in
its caller's rounding mode. This is a partial implementation of #920;
the shared approximation and other math models remain unchanged.

## Reproducer and policy

Base: `25febe36d7aedef77d4ed599212eefa073e4e3b8`.
For input bits `0x3f7fffff`, downward-rounded glibc `logf` returns
`0xb3800001`. The base model returned nearest-rounded `0xb3800000`,
so an assertion requiring the downward result incorrectly failed.

A static, noinline `logf_result` helper contains `FENV_ACCESS ON` and only
returns its double argument as float. The public wrapper has no pragma;
it evaluates `log_d(x)` before calling this helper. Thus only the final
double-to-float conversion uses the caller mode, following the existing
`difftime` model mechanism. Ordinary public/kernel operations retain
nearest rounding and their existing IR optimizations.
The earlier-defined `log_d` and `log_tail` helpers retain nearest-rounded
double operations. Their approximation is not reinterpreted as directed
arithmetic. `log1pf`, `atanhf`, `expf`, and fixed-rounding functions retain
their existing behavior. No loader, encoder, polynomial, or helper-copy
change is needed. This changes the returned value policy; it adds no
errno or floating-exception-flag emulation.

The tests cover 17 boundary/domain inputs in all four modes on both
ABIs, repeated identical input across six mode changes, two calls in
each mode, and a false nearest-result assertion. They also check that
`logf(1)` remains positive zero and that fixed-rounding operations keep
their specified behavior. All six configurations fail their expectations
on the exact base and pass with the change. The focused set totals 27
configurations: six new and 21 existing
rounding, fenv, scalbn, difftime, and log controls.

## Exhaustive native audit

The oracle calls the separately linked system glibc `logf`, with compiler
builtins disabled. To reproduce the LLVM model semantics, it computes
`log_d` in nearest mode, stores that double approximation, then performs
only its final float conversion in each caller mode. Compiling every
helper under the caller mode would test a different algorithm.

GCC uses `-O2 -frounding-math -ffp-contract=off -fno-builtin`; ILP32 also
uses `-m32 -msse2 -mfpmath=sse`. Each ABI and each of the four modes covers
all 4,294,967,296 float bit patterns: 34,359,738,368 comparisons in total.
All 16 shards completed successfully. NaNs are compared by classification,
not payload; infinity classification and zero signs are checked strictly.
There are no discrepancies greater than one ULP and no classification or
zero-sign discrepancies. This supports the existing one-ULP model
contract; it does not establish bitwise equality to glibc for every input.

| ABI | Nearest differences | Down | Up | Toward zero | Maximum ULP |
| --- | ---: | ---: | ---: | ---: | ---: |
| ILP32 | 416909 | 416728 | 416733 | 416729 | 1 |
| LP64 | 416909 | 416728 | 416734 | 416729 | 1 |

A separate stride sample covers 1,048,593 inputs per ABI and mode,
including 17 explicit controls. The 136 boundary/control comparisons
match finite glibc bits exactly; NaN payload equality is not required.
The existing fdlibm notice is preserved, and no coefficients change.

## Reproducing the optional native audit

`tests/logf_rounding_native.c` is not a CMake/default test. It consumes a
double-valued wrapper extracted directly from the production source,
rather than a second polynomial implementation. From the repository root:

```sh
python3 - <<'PYTHON'
from pathlib import Path
import re
from hashlib import sha256
s = Path("models/math.c").read_text()
def function(name):
    return re.search(r"^(?:static )?(?:double|float) " + name +
                     r"\([^\n]*\n.*?^}", s, re.M | re.S).group()
start = s.index("// The models below compute in double")
end = s.index("\n\n", s.index("static const double", start))
notice_and_constants = s[start:end]
bits = re.search(r"^union dbits \{.*?^};", s, re.M | re.S).group()
wrapper = function("logf").replace("float logf(",
                                    "double model_logf_value(")
wrapper = "\n".join(line for line in wrapper.splitlines()
                    if not line.lstrip().startswith(("#pragma", "//")))
assert wrapper.count("logf_result(") == 1
wrapper = re.sub(r"return logf_result\((.*)\);", r"return \1;", wrapper)
fingerprint = sha256(re.sub(r"\s+", "", wrapper).encode()).hexdigest()
assert fingerprint == (
    "d20953ccb7f352ab59b8b49497b72f8abb10f1270cbeec6198501ec510115e30"
), "This audit requires the unchanged log_d-wrapper source shape"
Path("logf-value.c").write_text("#include <math.h>\n" + bits + "\n" +
    notice_and_constants + "\n" + function("log_tail") + "\n" +
    function("log_d") + "\n" + wrapper + "\n")
PYTHON
gcc -O2 -frounding-math -ffp-contract=off -fno-builtin \
    tests/logf_rounding_native.c logf-value.c -lm -o logf-audit64
gcc -O2 -m32 -msse2 -mfpmath=sse -frounding-math \
    -ffp-contract=off -fno-builtin \
    tests/logf_rounding_native.c logf-value.c -lm -o logf-audit32
./logf-audit64 0 4294967296 1
./logf-audit32 0 4294967296 1
```

The full run divided each ABI into eight disjoint ranges of 2^29 inputs,
with eight workers at most. The final parameter is the stride: use 4093
for a quick sample instead of claiming exhaustive coverage. This sample
also appends the 17 boundary/domain controls. The helper extraction keeps
the fdlibm license notice and rejects a changed public-wrapper shape.
This RNE-helper audit is not evidence for a future replacement kernel.
The wrapper returns its double approximation;
the audit itself forces nearest mode for that step and applies the caller
mode only to the final conversion, matching the model IR policy.

## Initial whole-wrapper measurements

The initial whole-wrapper candidate's own suite completes 1,970 configurations
with zero failures and one
existing skip (467.34 s at two workers). The imported sample completes
937 configurations with zero failures and 477 existing skips (38.30 s).
The optional native audit's documented extraction and build commands also
pass the stride sample on both ABIs; C tokens match the exhaustive audit.

The historical 18-input screen uses original fixture revision
`f3feef51a07ffe7c6ef58f3da3b7fe041af4fd25`; all input hashes match the
previously verified original blobs. Cases 1-17 use incremental BMC and the
unreach-call property, ILP32 except case 11 LP64. Case 18 uses the
historical `--unlimited-k-steps` invocation with the default ABI. Limits
are 200 wall seconds and 6 GB address space per execution. Three timing
workers run only after all native, build, and correctness jobs finish.
Each pair uses one fixed CPU, with alternating base/head order. Recorded
metadata includes actual CPU and affinity, complete controlled environment,
working directory, exact argv, order position, and caps.

All 18 pairs complete with matching verdicts and no censored runs. Their
maximum RSS increase is 3.8%; the maximum CPU increase is 9.5% (case 18).
Prepared IR is byte-identical for 17 inputs. Case 12 calls `logf` and
changes to the intended constrained wrapper; its shared helpers do not
change. These shared-host measurements do not establish a general speedup.

| ID | Base CPU s | Head CPU s | Base MiB | Head MiB |
| --- | ---: | ---: | ---: | ---: |
| 1 | 98.91 | 97.21 | 755.9 | 773.9 |
| 2 | 90.14 | 91.45 | 800.0 | 777.1 |
| 3 | 92.20 | 91.65 | 763.1 | 771.7 |
| 4 | 98.62 | 98.71 | 787.7 | 795.0 |
| 5 | 106.29 | 106.58 | 293.5 | 289.3 |
| 6 | 103.67 | 102.89 | 305.2 | 305.0 |
| 7 | 101.44 | 102.75 | 236.7 | 235.1 |
| 8 | 103.26 | 103.32 | 891.9 | 872.4 |
| 9 | 1.33 | 1.26 | 138.2 | 138.3 |
| 10 | 0.93 | 0.96 | 129.5 | 129.3 |
| 11 | 114.25 | 114.54 | 264.1 | 274.0 |
| 12 | 11.85 | 8.45 | 211.4 | 176.2 |
| 13 | 102.85 | 106.18 | 689.0 | 685.6 |
| 14 | 9.65 | 9.66 | 172.1 | 168.1 |
| 15 | 84.07 | 84.84 | 312.8 | 311.4 |
| 16 | 7.10 | 7.18 | 132.9 | 132.7 |
| 17 | 81.39 | 82.29 | 746.4 | 733.7 |
| 18 | 84.27 | 92.27 | 517.9 | 522.2 |

Reversed-order repeats use each case's original measured CPU. Case 12
remains 10.98 / 7.96 CPU seconds (base / head), with 222.9 / 176.8 MiB
peak RSS. Case 18 becomes 81.60 / 82.59 CPU seconds (+1.2%), with
511.2 / 516.5 MiB. The actual `lib_logf_false` RUN (`--multi-property`)
measures 2.05 / 2.01 CPU seconds and 192.4 / 191.8 MiB. These observations
do not identify a material regression in this main-only change.
All six base/head executable and model hashes remained unchanged during
this initial whole-wrapper screen and its reversed repeats.

Case names, relative to SV-Benchmarks `c/`:

1. `combinations/Problem05_label40+token_ring.02.cil-1`
2. `combinations/Problem05_label41+token_ring.01.cil-1`
3. `combinations/Problem05_label44+token_ring.02.cil-1`
4. `combinations/Problem05_label47+token_ring.01.cil-1`
5. `combinations/gcd_1+newton_2_5`
6. `combinations/gcd_1+newton_3_5`
7. `combinations/gcd_2+newton_3_7`
8. `floats-nonlinear/coral-benchmark20`
9. `hardness/hardness_kloop_100_1loop_file-46`
10. `hardness/hardness_kloop_50_1loop_file-76`
11. `hardware-verification-bv/btor2c-lazyMod.brp2.4.prop1-func-interl`
12. `neural-networks/log_5_unsafe.c-amalgamation`
13. `neural-networks/poly_8_8_8_thresh_3_unsafe.c-amalgamation`
14. `neural-networks/softmax_7_unsafe.c-amalgamation`
15. `seq-pthread/cs_fib_longer-1`
16. `hardness/hardness_kloop_100_1loop_file-172`
17. `nla-digbench-scaling/fermat1-ll_valuebound20`
18. `uthash-2.0.2/uthash_SFH_test9-2`

## Rejected whole-wrapper integration with PR #932

Actual main is still the base above, and PR #932 remains open at
`69a85b62c5ad4005bc3bc28da03424dd2177ffa3` during this check. A separate
copy combines its Arm kernel with the public-wrapper pragma; neither
published branch is changed. Unlike the main-only fdlibm wrapper, the
ported public body contains polynomial arithmetic. Applying the pragma
there makes that arithmetic dynamic as well. The old-helper exhaustive
audit is explicitly not proof of the replacement algorithm.

The replacement's own native oracle, compiled with caller-mode arithmetic,
finds zero non-NaN bit differences in 1,048,589 sampled inputs per ABI and
mode (stride 4093 plus its 13 controls). This is sampled evidence, not a
new exhaustive directed-mode claim. Eleven integration configurations
pass, including the boundary/repeated-mode/fixed-round controls and the
PR #932 rounding fixture promoted only in this temporary copy.

However, this direct combination regresses performance materially:

| Input | PR #932 CPU s | Combined CPU s | Base KiB | Combined KiB |
| --- | ---: | ---: | ---: | ---: |
| log_5 unsafe | 7.05 | 16.99 | 169448 | 179072 |
| lib_logf_false | 1.57 | 6.34 | 175612 | 185192 |

Both verdicts match. This combination is not qualified for adoption on
these measurements. Its caller-mode polynomial differs from the intended
nearest-helper/final-conversion policy, so merge ordering requires an
explicit integration decision; main-only results do not establish a safe
combined performance result.

## Rejected nested-block integration

An intermediate candidate narrowed the pragma to a nested block containing only
`return value`. Main's `log_d(x)` and the combined PR #932 polynomial
compute their double `value` before entering that block. This preserves
the intended RNE approximation in both implementations and avoids making
the replacement's polynomial caller-rounded. No helper cloning, loader
rewrite, or polynomial edit is needed. The rejected whole-function
candidate and its measurements remain separate evidence.

This intermediate own suite completes 1,970 configurations with zero failures
and
one existing skip (127.37 s, eight workers). The imported sample completes
937 configurations with zero failures and 477 existing skips (142.72 s,
two workers). The focused main set passes all 27 configurations; the
combined copy passes 12, including the PR #932 rounding fixture promoted
only in that unpublished copy.

At both ABIs, main's public wrapper has nine constrained operations, of
which only the final float truncation is dynamic; its other rounding
operations explicitly use nearest. The combined wrapper has 27
constrained operations, again with exactly one dynamic final truncation
and 20 explicitly nearest-rounded operations. Clang's use of constrained
operations throughout such a function does not make their modes dynamic.
`log_d`, `log_tail`, `log1pf`, `atanhf`, and `expf` bodies remain unchanged.

The full 2^35-comparison audit above is reused for its unchanged semantic
policy: RNE double helpers followed by caller-mode conversion. It is not
a new exhaustive run for this syntactic narrowing. The guarded optional
oracle's fresh sample again has 99 nearest and 111 differences in each
other mode per ABI, all one ULP, and zero classification/zero-sign errors.
For the combined replacement, a new RNE-kernel/caller-cast sample covers
1,048,593 inputs per ABI and mode with zero non-NaN bit differences. This
new sample is distinct from the rejected caller-rounded-polynomial audit.

Seventeen unaffected guard prepared modules are byte-identical to their
previously measured heads, so those timings are explicitly reused rather
than described as new final-candidate runs. The affected log task and the
actual mixed-log RUN watch are measured again for both main-only and
combined candidates after all correctness/native work finishes.

Its affected-case measurements are:

| Candidate | Input | Base CPU s | Head CPU s | Base KiB | Head KiB |
| --- | --- | ---: | ---: | ---: | ---: |
| Main only | log_5 unsafe | 11.12 | 8.24 | 228752 | 181088 |
| Main only | lib_logf_false | 2.11 | 2.03 | 196812 | 196996 |
| PR #932 combined | log_5 unsafe | 7.04 | 16.78 | 169068 | 177112 |
| PR #932 combined | lib_logf_false | 1.59 | 6.49 | 174952 | 185992 |

Every execution completes with its expected verdict and no censoring.
The main-only final candidate clears these checks, but the combined copy
still regresses despite the corrected RNE-kernel mathematical policy.
Clang emits constrained operations throughout the function containing a
nested pragma, even when most of those operations explicitly use nearest.
This leaves an IR/optimization representation difference from the plain
FP replacement kernel. These measurements establish the interaction;
they do not isolate its exact solver-cost mechanism.

No combined adoption is claimed. A future integration would need to keep
the replacement's RNE computation separate from the pragma-bearing
wrapper and validate the resulting IR/native behavior and formula cost.
The main-only change remains independent of PR #932, and its source
contains no copy of that kernel.

## Final isolated conversion helper

The final strategy moves the pragma into a static, noinline
`logf_result(double)` helper containing only the float return conversion.
The public model calls `logf_result(log_d(x))` with no pragma of its own.
For both ABIs and both implementations, public `logf` has zero constrained
operations, while the helper has exactly one constrained dynamic float
truncation. Early NaN/domain/infinity returns are preserved, and the
positive-zero result at one passes every mode. No approximation helper is
cloned, extracted, or changed, and no polynomial coefficients change.

The original 2^35-comparison native audit applies to this same RNE-helper
then caller-cast policy. It is reused, not described as a new full sweep.
The optional oracle removes only the conversion-helper call from its
extracted double wrapper and checks an exact token fingerprint, so a
replacement kernel is rejected instead of silently reusing this proof.
A fresh combined-kernel sample covers 1,048,593 inputs per ABI and mode
with zero non-NaN bit differences. The six main mode/CSE configurations
and 12 combined boundary/repeated/fixed-round configurations pass.

The required early combined PR #932 comparison clears the performance
gate before starting full suites:

| Input | PR #932 CPU s | Combined CPU s | Base KiB | Combined KiB |
| --- | ---: | ---: | ---: | ---: |
| log_5 unsafe | 7.04 | 7.04 | 167492 | 169144 |
| lib_logf_false | 1.57 | 1.58 | 175676 | 175660 |

Both verdicts match with no censoring. Peak RSS increases by 1.0% on the
log task and is flat on the mixed watch. This is a bounded integration
check, not a new full combined benchmark suite.

The final helper own suite completes 1,970 configurations with zero
failures and one existing skip (126.25 s, eight workers). The imported
sample completes 937 with zero failures and 477 existing skips (143.80 s,
two workers). The guarded native extraction/build smoke passes both ABIs,
with the same 99 nearest and 111 directed one-ULP sample differences as
before. The exhaustive semantic-policy audit is not rerun.

Seventeen guard prepared modules remain byte-identical to the previous
measured heads, and their timings are explicitly reused. The affected
prepared module retains ordinary public `logf` and the isolated dynamic
conversion helper. All six final main/combined executable and model
hashes remain unchanged through validation and measurement.

The final fresh main-only affected measurements are:

| Input | Base CPU s | Helper CPU s | Base KiB | Helper KiB |
| --- | ---: | ---: | ---: | ---: |
| log_5 unsafe | 11.41 | 11.96 | 227668 | 229712 |
| lib_logf_false | 2.17 | 2.16 | 196848 | 196936 |

Both verdicts match with no censoring. The log task costs 0.55 CPU seconds
more (+4.8%), with 0.9% higher RSS; the mixed watch is flat. This modest
cost is reported rather than described as a speedup. The final strategy
corrects caller-mode results without the material combined regressions
of the rejected whole-function and nested-block pragma placements.

### Resolving the future PR #932 merge

Keep its public special cases and polynomial as ordinary nearest-rounded
operations. Introduce the identical `logf_result` helper outside the
public function, then change only its final return from
`return y * r2 + (y0 + r);` to
`return logf_result(y * r2 + (y0 + r));`. Do not put a whole-function or
nested pragma in the polynomial body. Any merge conflict at the original
`return log_d(x)` must be resolved to this helper call explicitly.
The PR #932 rounding fixture must be promoted to CORE in that resolved
merge when both changes are present, as demonstrated only in the
unpublished integration copy here.
Neither published PR #932 nor its tests were modified by this work.

Follow-up issues: #920 tracks the remaining caller-sensitive math models.
