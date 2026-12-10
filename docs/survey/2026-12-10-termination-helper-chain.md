# Termination proof copy: no inlining of helpers whose result no branch reads (#1314)

Under the termination property, `analysis::termination` makes a copy of the
module and inlines every loop-free callee that is total integer code, so that
an assumption in the callee (`assume_abort_if_not`) reaches the caller's
loops, and SCEV sees the callee's result. It inlined into every function the
proof visited, round after round, until no such call was left. A chain of
helpers of depth d, each calling the next twice, then ends with 2^d copies
of the last helper in the caller, and 2^i in each helper i on the way.

## Probe

`scratch/gen.py chain d` from #1247: `f0(a) = a * 3 + 1`,
`fi(a) = fi-1(a) ^ fi-1(a + 1)`, and main runs `s = fd(s)` in a
`while (__VERIFIER_nondet_int())` loop, with `--unwind 2` and the termination
property, pinned to three cores of the loaded main machine.

| d | before | after |
|---|---|---|
| 8 | 0.19 s, 47 MB | 0.16 s, 44 MB |
| 10 | 0.29 s, 64 MB | 0.16 s, 44 MB |
| 12 | 0.85 s, 132 MB | 0.18 s, 44 MB |
| 14 | 3.72 s, 402 MB | 0.28 s, 45 MB |
| 16 | 12.2 s, 1,484 MB | 0.63 s, 45 MB |

The time left after the change is the walk, which calls fd 2^d times per
iteration by its nature; memory no longer grows.

## Fix

No size limit: a limit can drop a count SCEV would find. The rule is exact
instead. A helper is a loop-free function that is total integer code without
an assumption once its own helper calls are inlined (a fixed point over the
visited functions, with `totalIntegerSSA` checking calls to helpers the way it
checks calls within a recursive component). Inlining a call to a helper can
give SCEV nothing but the call's result. In each function, the instructions
that can matter are everything but the pure integer operations
`totalIntegerSSA` allows (so branches, switches, assumptions, loads, stores,
address arithmetic, other calls and returns to a caller), and their operands,
transitively. A helper call outside that set has a result no branch,
assumption or memory access depends on, so a fresh nondet value replaces it,
as `removeDescendingRecursion` already does for a recursive call (the code that
does that is now one function both use). The entry's return value is not
counted, as returning from it ends the run. The inlining loop then runs only
over the functions the entry still reaches, so helpers nobody calls any more
are not inlined into each other either.

Where the result does reach a branch (`while (s > 0) s = fd(s);`) the chain
is still inlined in full: that code is what SCEV reads.

## Checks

Every RUN line that names termination (361 files, 575 runs) gave the same
verdict and the same proof line ("SCEV bounds every loop", "A linear ranking",
"Argument descent", or the reason after "Termination not shown without a
walk") with the binary before and after. 435 runs give a verdict; the other
140 are FUTURE tests with flags Vereda lacks, which stop before the analysis.

`tests/vereda/termination_helper_chain.c` has a chain of depth 20 whose result
no branch reads and a helper `next` whose result bounds the loop, and expects
the SCEV proof, with -m32 and -m64; it agrees with a native run under ASan and
UBSan. It takes 0.24 s and 46 MB; the binary before the change ran out of its
4 GB after 28 s. A build that replaced every helper call, `next` included,
fails it with "SCEV cannot bound the loop", so it checks both halves of the
rule.

Follow-up issues: none filed. A chain whose result reaches a branch is still
inlined in full, exponentially; making that cheaper needs SCEV to read a
call's result without inlining it, which this change does not try.
