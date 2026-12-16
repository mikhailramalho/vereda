# Finite thread coverage and useful BMC deepening

`esbmc-unix2/01_pthread33` has no loops. Its worker falls off its end,
and main joins into a private result slot that is never read. The SC
encoding treated every non-null result destination as an observed result.
Its arbitrary missing pointer result consequently failed the result-domain
coverage obligation. The atomic region after the join was already supported;
a separate safe/false pair confirms that shape independently.

A join destination is now considered unobserved only when its underlying
object is a private alloca and every alias is confined to stores, unused
loads, lifetime markers, or join destinations. Other uses retain the
coverage obligation. The result is still written, and ordinary access
checks remain. Worker return provenance records undefined SSA values and
uninitialized private reads, including merged returns. An observed result
must be defined as well as belonging to the admitted pointer domain.
This is conservative for merged undefined arms. It never justifies a proof
by choosing an arbitrary value for a missing result.

Previously the driver interpreted every failed coverage obligation as an
insufficient bound. `Check::boundCut` now identifies actual loop and recursion
cuts, at their common construction site. Both solver modes check ordinary
properties first, unsupported coverage second, and bound cuts last. Thus a
cut cannot mask an unsupported obligation, while a defined counterexample
still wins. The BMC driver returns UNKNOWN immediately for unsupported
coverage or a recorded incomplete walk. Only an actual bound cut requests
another bound. The unwinding-only deferral and SMT dump paths use the same
distinction. K-induction consumes the same base-case result and therefore
also stops. Terminal coverage failures claim the base result before printing,
so a parallel inductive worker cannot prolong an exhausted base. Sequential
programs receive the same treatment.

The PR-head binary reproduced ten walks, at bounds 1 through 384, for
`01_pthread33`, ending UNKNOWN in both ordinary BMC and k-induction. The
changed binary proves SUCCESSFUL at bound 1, and also with explicit unwind
1. Its imported test changes only MODE and recorded verdict.

Six thread regressions cover unused missing returns, observed potentially
missing returns, and atomic regions in main after join. Each runs BMC,
k-induction, and explicit unwind 1. The safe-looking observed-result case
must remain UNKNOWN; its false twin reaches an error on a defined worker
path before consuming any absent result. The native replay chooses the
defined arm, since native execution cannot establish a verdict for undefined
behavior. Every new C source was compiled and run with ASan and UBSan; safe
executions returned zero and false executions reached the error exit 42.

A sequential regression prints a valid long string beyond the modeled
library search coverage, then reaches a loop bound. Before the change it
deepens; after the change it returns UNKNOWN at bound 1 with the string-read
reason, with and without induction. A solver regression checks admission
priority over a previously inserted bound cut, and counterexample priority
over both, in both solver modes. All twenty C regression runs and the
solver regression pass. The existing parallel-incompleteness test now accepts
either an earlier defined counterexample or UNKNOWN at its unsupported read,
instead of requiring deepening past that read. The UNKNOWN properties table
is retained. The concurrency selection passed all 676 cases. Both full
`vereda` suite halves passed, 3554 cases each, with no failures. The final
focused selection passed 34 cases, including the native witness helpers.

Follow-up issues: none
