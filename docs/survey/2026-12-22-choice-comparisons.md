# Comparisons over choices and masks

Reuse the bounded equality traversal for ordered comparisons of nested constant
choices. Compare only the selected slice of a shifted AND mask and reject
impossible AND and OR equalities. Drop common extension bits from both sides
even when the source widths differ.

Against 76baac707, six alternating paired runs on 300 independent nested
choices compared unsigned against 13 took 40.3 versus 25.3 ms median including
process startup and Bitwuzla. Retained records before solving fell from 4,212
to 3,311. This is a synthetic probe.

The direct folding test checked equivalence against native Bitwuzla operations.
All 265 focused CTests passed after building and rerunning float_choice_cmp.

Follow-up issues: none.
