# Scalar summaries in counterexamples

Part of #1146. A deterministic scalar summary evaluates its accumulator at a
symbolic iteration. That value satisfies the recurrence modulo its bit width,
but need not precede the first source-level overflow. Printing it as an ordinary
concrete state therefore overstates what the counterexample establishes.

In `github_5188_bounded.c`, the reported `b = 207` has its first signed overflow
after 10,374,317 additions, with `prod = 2147483619`. The old trace instead
printed `prod = 2147483624` at a later modular alias. Native UBSan confirms
the earlier overflow; the FAILED verdict and its source property are valid.

The walker now records an unreplayed scalar-summary event under the actual
nonempty-loop guard. Text output preserves the concrete prefix and violated
property, labels the summary, and omits later assignments and assumptions.
Violation witnesses decline a reached unreplayed summary with its location.
Failures before it, zero-trip paths, and existing nondeterministic-summary
witness replay remain supported. Trace rollback removes the event normally.

The original overflow example and a body-skipped scalar summary detect the
change at both C widths. Unit controls cover prefix preservation, suffix
omission, false entry guards, earlier failures, rollback and nondeterministic
witness replay. The final relevant text/witness/summary suite passes 240 tests.
The full own run passes 3,714 tests with five existing skips. One older
expectation requires summarized values; after updating it to require the label,
the final relevant suite passes. No verdict expectation changes.

This does not reconstruct the earliest native execution or expand large loops.
Follow-up issues: #1296 (earliest-native scalar overflow replay).
