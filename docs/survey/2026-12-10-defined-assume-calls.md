# Defined assumption and assertion functions

The explicit-state interpreter dispatched `__VERIFIER_assume` and
`__VERIFIER_assert` by name before checking for program-defined bodies.
A defined assumption function that returned normally for zero was treated
as a pruning assumption. A defined assertion function could similarly have
its reachable error skipped. Both cases incorrectly returned TRUE (#1301).

Only declarations now use these two builtin interpretations. Defined bodies
run through the ordinary callee interpreter, which falls back to the walker
when their effects cannot be interpreted concretely. Reach-error handling
is unchanged.

Both failing programs change from SUCCESSFUL to FAILED at 32 and 64 bits.
Harmless defined functions retain their returned values and the finite-state
proof; compatible bodyless assumption and assertion declarations also retain
their proofs.

All 46 focused configurations and seven active imported control-flow tests
pass. The own suite passes 3,718 tests with five existing skips.
