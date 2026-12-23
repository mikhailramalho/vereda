# Comparisons over choices and masks

Reuse the bounded equality traversal for ordered comparisons of nested constant
choices. Reject impossible AND and OR equalities. Drop common extension bits from both sides
even when the source widths differ.

Against 76baac707, six alternating paired runs on 300 independent nested
choices compared unsigned against 13 took 40.3 versus 25.3 ms median including
process startup and Bitwuzla. Retained records before solving fell from 4,212
to 3,311. This is a synthetic probe.

The direct folding test checked equivalence against native Bitwuzla operations.
All 265 focused CTests passed after building and rerunning float_choice_cmp.

An eager shifted-mask rewrite changed solver behavior. Replacing a masked
equality with an extract raised free_after_bodyless_call_maybe_null_store
to 19.6 s and 787 MB, and incremental-26 to 130.7 s. Disabling just this
rewrite restored both. Against 7621f2fa1 the final version took 1.445 vs
1.440 s on the first test (three alternating pairs) and 105.6 vs 103.8 s
on the second (one pair). Both verdicts were unchanged.

Follow-up issues: none.
