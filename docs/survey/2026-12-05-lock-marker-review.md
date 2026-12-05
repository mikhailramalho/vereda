# Simplify the unsupported LOCK marker

Invalid LOCK forms insert an opaque __vereda_unsupported_lock call before
the unchanged assembly. The walker recognizes its name, following the
existing unsupported-longjmp pattern, and reports the source location.
The metadata registry, exported loader query and per-walk cache are gone.
Registry-specific tests are removed; reached/dead paths and valid locked
memory operations remain covered.

The rebuilt verifier passes 44 focused assembly tests, 2080 own tests
(with three existing skips), and eight active imported atomic tests.
Native checks on ILP32 and LP64 confirm seven invalid forms execute SIGILL,
while valid memory operations and pointer exchanges succeed.

The 725-module kernel comparison used the same corpus as #947. Prepared
IR is identical in 724 pairs. The cfi_cmdset_0001 module adds markers before
two existing byte operations through i64 memory views; the original
assembly remains unchanged. Those widths were already unsupported by the
atomic lowerer. Both bounded runs report UNKNOWN at an earlier global
alias, so this case supplies no new answer or reached-marker claim.

These checks validate the marker change and kernel compatibility. They
are not performance measurements; the earlier surveys retain their
historical timing observations.

Follow-up issues: #945 covers historical timing attribution.
