# Caller rounding for logf

The public `logf` model rounds its double approximation to float in the
caller's rounding mode. This implements the logf slice of #920 without
changing its approximation arithmetic or the policies of other models.

## Integration after the table implementation

The original implementation, commit 4704502030a2c44478a8555c2acbc88225dcba07,
was based on 25febe36 and used the fdlibm double helper. Main subsequently
merged #932, which replaces the float approximation with a table kernel.
This revision integrates main bf0c420e and preserves that kernel exactly.
Its only production difference from main is a static noinline
`logf_result` helper with `FENV_ACCESS ON`, and a call to that helper at
the final double-to-float conversion. The public function and its
polynomial retain ordinary nearest-rounded operations. Early domain,
NaN and positive-zero returns remain unchanged.

A whole-function pragma would also make the polynomial arithmetic
caller-rounded. That is a different algorithm and is not the policy
validated here. No coefficients, tables, loader rules, fixed-rounding
functions, errno behavior or exception flags change.

For input bits `0x3f7fffff`, downward-rounded glibc returns `0xb3800001`.
Nearest rounding produces `0xb3800000`. Repeated calls with the same
input across rounding changes must therefore preserve the conversion's
rounding dependency rather than reuse the nearest result.

## Current validation

The focused set has 31 passing configurations, including both ABIs of
boundary/domain, repeated-mode, false-result, fenv, difftime, fixed-round,
subnormal and table-kernel controls. `lib_logf_rounding.c` is promoted to
CORE because the linked table model now honors its expected conversion
policy. The obsolete fdlibm hash-based native harness is removed.

Disassembly of each ABI's model records zero constrained operations in
public `logf` and the table selectors. `logf_result` has exactly one
constrained conversion with dynamic rounding. This checks that the
approximation remains nearest-rounded and only the result conversion
uses the caller mode.

A fresh native audit extracts the actual table kernel from this source,
including its license, and computes its double result in nearest mode.
Only the final float conversion runs under each caller mode. A volatile
function pointer calls the separately linked system glibc `logf`; compiler
builtins and FP contraction are disabled. GCC flags are `-O2
-frounding-math -ffp-contract=off -fno-builtin`; ILP32 also uses `-m32
-msse2 -mfpmath=sse -fexcess-precision=standard`.

Each mode and ABI checks 1,048,576 evenly spaced bit patterns plus 17
explicit boundary/domain cases: 1,048,593 comparisons per mode and ABI,
8,388,744 total. Both ABI logs report zero finite-bit discrepancies in
all four modes. NaNs are compared by classification rather than payload;
infinities and signed zero are checked strictly. This is sampled evidence,
not an exhaustive four-mode result for the new table kernel.

The earlier exhaustive 34,359,738,368-comparison audit covered the old
fdlibm kernel and remains archived with the original commit. It is not
claimed as proof for the merged table implementation. The separate #932
nearest-mode audit applies to the unchanged approximation source.

Affected paired watches use the exact main bf0c420e binary and the final
helper binary, with no own correctness/build jobs running. Both retain
the FAILED verdict. Each pair runs on the same recorded core, baseline
first, with a 200-second wall cap and 6 GB address-space cap:

| Watch | Core | Base/head CPU seconds | Base/head peak KiB |
|---|---:|---:|---:|
| ILP32 log_5_unsafe | 1 | 6.93 / 6.94 | 166468 / 171180 |
| lib_logf_false actual RUN | 0 | 1.58 / 1.57 | 174984 / 175056 |

All four executions completed without censoring. These are checks for a
material regression rather than evidence of a speedup. Two earlier
launches failed before compilation due to a relocated clang path; their
error executions are retained separately and excluded from measurements.

Follow-up issues: #920 tracks rounding policies outside this logf slice.
