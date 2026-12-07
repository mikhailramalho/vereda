# Termination of loops whose exit reads a fixed memory cell (#360)

`Prover::visit` (`src/analysis/termination.cpp`) needs SCEV to bound a loop,
or an object bound. A loop such as `while (a[i] > 0) a[i]--` or
`while (*p > 0) (*p)--` keeps its counter in memory, which SCEV cannot see;
#964's `promoteProofCells` only promotes private, initialised allocas
accessed directly.

When every other proof route fails, the prover now tries one more copy of
the program. In each innermost loop that SCEV cannot bound, if every load and
store in the loop uses the same loop-invariant address expression (compared
structurally down to identical SSA values, never by SCEV equality) with one
type, and the only calls are nondet, check and assume builtins, nothing else
in the loop can write that cell. One iteration is peeled, a store of the cell
must then dominate the residual loop's preheader, and the residual loop's
reads are forwarded through a register via a temporary alloca and mem2reg;
the real stores stay. Undef or poison introduced by peeling or LCSSA repair
rejects the copy, and the transformed functions must pass LLVM's verifier.
A fresh prover must bound every reachable loop on that copy; otherwise the
earlier result stands. The walked program is not changed.

## Measurements

All 2,635 termination tasks, unwind 1, two passes: 983 TRUE against 969 on
#964 (PR #1034) and 946 on main, so 14 gains over #964 and 37 over main,
none lost, no expected-false task answered TRUE, and CPU up 3% (568 s
against 550 s). Eleven new tests (four finite cells: pointer, indexed array,
packed field, returned counter; seven infinite controls: reset, pointer
alias, index alias, callee write, conditional write, packed address, live
counter) at both widths.
