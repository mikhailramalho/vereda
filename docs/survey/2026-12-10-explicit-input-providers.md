# Explicit-state input providers

The explicit-state search replaced any integer call named
`__VERIFIER_nondet_*` with an input choice, including functions defined by the
program. A noinline provider that could call `reach_error` was skipped,
allowing the search to report success for a failing program (#1298).

Only directly called declarations with compatible zero-argument signatures,
C calling conventions, returning behavior and no operand bundles are now
eligible. Defined functions, aliases and incompatible calls fall back to the
walker. Exact zero-fixed-argument variadic declarations remain supported.

The reproducer changes from SUCCESSFUL to FAILED at both widths. Focused
controls retain ordinary input proofs and reject incompatible providers.
The own suite passes 3,713 tests with five existing skips. All 41 focused
explicit-state configurations and seven active imported control-flow tests
pass. Eleven API cases cover provider eligibility and fallback.
