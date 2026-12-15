# Value-dependent printf integer counts (#1803)

The supplied main binary reports FAILED for the issue's loop at both pointer
widths, although `%*u` with width one and an unsigned argument below 200 writes
one to three characters. The current source already bounds integer conversions
by the argument type. That still allows ten characters for an unsigned int,
losing the relation between the argument and the path condition. The spurious
base-case failure occurs at the second loop iteration.

The bodyless printf summary now carries an exact symbolic prefix count beside
its existing interval. For an unsigned magnitude v in radix r, its digit count
is `1 + sum(v >= r^k)` over the representable positive powers of r. These are
bit-vector comparisons with constant thresholds. They preserve correlations
with branch conditions and the arbitrary iteration used by k-induction; no
new loop invariant, unwinding bound, division loop or timing decision is needed.
For signed decimal conversions the magnitude uses bit-vector subtraction and
unsigned comparisons, including the minimum signed value.

The expression includes promoted-argument narrowing, sign flags, constant
precision (including zero), octal and hexadecimal alternate forms, field
padding and constant star widths. Exact contributions compose with literals,
other exact contributions and consecutive `%n` destinations. Grouped output
uses the exact expression only in the C numeric locale. Unknown contributions
continue to use the existing intervals or unconstrained fallback. The existing
INT_MAX prefix bound must hold before using the expression, so no extra
representability assumption is introduced. All pointer/store checks, `%n`
integer narrowing, and the possibility that output failure leaves the old
value and initialization state unchanged remain in place.

The issue program and the loop regression prove by k-induction at bound one.
The FAILED loop twin uses width three and a strict bound of three, giving a
real failure on the second iteration within the requested base-case bound.
The second pair checks precise lengths, literal accumulation, repeated `%n`,
negative widths, zero precision, alternate forms, signed-char narrowing,
full-width hexadecimal and decimal thresholds, and signed integer minima.
All four tests run at both pointer widths with only verifier builtins and
`reach_error` under the reachability property.

A selected comparison of 49 configurations against the supplied main binary
has six corrections from FAILED to SUCCESSFUL (the issue and the two safe
regressions at both widths), no wrong answers and no lost answers. Existing
controls cover count narrowing, output failure, large widths, untrusted
printf declarations, grouping and induction effects. After extending the
full-width decimal checks, the affected four configurations were checked
again with the same results.

Clang 21 ASan+UBSan builds of all new tests agree with their expectations on
LP64 native execution and ILP32 execution through qemu-i386. Native ILP32
execution is blocked by the sandbox: even a sanitizer-free program returning
zero is killed by SIGSYS before main. Thus emulation supplies additional
ILP32 evidence, but native ILP32 sanitizer execution remains unverified here.
The issue program also passes the sanitizer checks in both execution modes.
The exact-integer pair is exercised at zero, digit/radix boundaries, signed
boundaries, the largest unsigned value and the top decimal threshold.

The vereda ctest label was launched in its two requested halves, 3,254 tests
each, under the 295-second KILL deadline. Unfinished and launch-affected checks
were repeated. The final per-name results are 6,283 passed and 223 skipped;
two existing FUTURE configurations of `summary_count_accumulator` remain
unverified at the deadline, including their continuation attempts. That test
has no printf calls. The final focused check (eight new configurations and
two existing launch-sensitive checks) reports `100% tests passed, 0 tests
failed out of 10`. The full label is not claimed green.

Follow-up issues: Exact counts for symbolic field widths and precisions and for locale-dependent grouping retain their existing conservative models; native ILP32 sanitizer validation needs an environment permitting ILP32 execution; the existing FUTURE nested accumulator configurations remain unverified at the imposed test deadline.
