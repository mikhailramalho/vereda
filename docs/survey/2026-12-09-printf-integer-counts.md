# Counts after integer printf conversions (#1132)

At main 41b61334, `printf("%d%n", 7, &n)` could store INT_MIN to an
initially zero `n`. The count became unconstrained after any conversion
other than `%c`, producing a false failure for `assert(n >= 0)`.

The walker now keeps a count interval through d, i, u, o, x and X, using
the integer width, field width and precision. This is limited to genuine
libc declarations with matching prototypes and C calling conventions.
Constant star widths and precisions are accepted; grouping, unknown
lengths and a prefix that can exceed INT_MAX retain the old fallback.

Consecutive `%n` conversions share a count. The count is narrowed for
`%hhn` and `%hn`, so their stored values can be negative. A possible output
error before `%n` preserves the old target and its initialization state;
it does not replace an initially negative target with a nonnegative one.
The existing exact literal and `%c` paths are unchanged.

Six new configurations, three programs at both pointer widths, change
from FAILED to SUCCESSFUL. Nineteen negative configurations retain
FAILED, including signed narrowing, output-count overflow and untrusted
names, prototypes and calling conventions. The original issue's program
also changes from FAILED to SUCCESSFUL at both widths. Two huge-width
compatibility configurations keep SUCCESSFUL.

Twenty-four native LP64/ILP32 glibc 2.42 runs give eight successful and sixteen
assertion-failure outcomes. The positive programs also pass LP64 ASan and
UBSan. The malformed-ABI cases are verifier-only controls. Additional
probes check precision zero, alternate octal, output failure and counts
beyond INT_MAX; those counts need not be nonnegative.

The own suite passes 3,719 tests with five existing skips; the imported
printf/stdio sample passes 40 with eleven skips. Six unchanged controls
have identical SMT and check/symbol counts. Before the final width-parser
separation, the ordinary 27_exStbFb pair also retains FAILED with the same
checks and symbols; those are not timings of the final binary.

Follow-up issues: #1132 (remaining formats), #1273 (floating counts).
