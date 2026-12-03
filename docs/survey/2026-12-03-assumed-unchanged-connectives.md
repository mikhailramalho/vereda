# Keep unchanged connectives in `Terms::assumed`

Recorded 2026-12-03. Adopted.

`Terms::assumed` rewrites a term under known bounds, rebuilding a node only
when an operand changed, except for Not, And and Or: those it always rebuilt
through `lnot`, `land` and `lor`. Rebuilding a connective whose operands did
not change gives the same term, since each of those builders ends in `make`
on operands its folds have already tried, but it repeats every fold: the node
lookups of both operands and their children, `conjunct`'s walk up the guard
spine and the hash of the final `make`. Path guards are long chains of these
connectives, so this was most of the time `assumed` took.

Found while profiling #788. On ECA Problem18_label10 (`--unwind 9
--no-unwinding-assertions --dump-smt-only`, one core, main `9b830d2c`) the walk
went from 5.01-5.40 s to 3.69-3.75 s over 3 runs a side, and the SMT formula is
byte for byte the same. With incremental BMC (no `--unwind`) the walk summed
over all bounds went from 4.0 s to 2.8 s; solving time (23.8 s against 24.1 s)
and the verdict stayed the same.

On main `9b830d2c`, `ctest -L vereda` passes (the existing
`path_facts_late_branch` skip).
