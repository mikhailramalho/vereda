# keepExpiredLocals reads a local's own events, not the whole function

Issue #1234. `keepExpiredLocals` (src/ir/load.cpp) decides, for each local
with a `lifetime.end`, whether some access may come after its life has ended.
It did so by walking every instruction of every block once per local.

## Measured

Two probes, `--unwind 1`, wall time of the whole run, on a loaded machine
(so read the growth per doubling, not the seconds). `locals_` is a `main`
with N block-scoped `int a[4]` passed to a function, all in one basic block;
`branchy` is the same with an `if` in each scope, so about 3N blocks.

| N | locals_ before | locals_ after | branchy before | branchy after |
|---|---|---|---|---|
| 1000 | 0.68 s | 0.37 s | 0.98 s | 0.58 s |
| 2000 | 1.15 s | 0.71 s | 2.48 s | 1.14 s |
| 4000 | 3.57 s | 1.67 s | 7.35 s | 2.36 s |
| 8000 | 13.07 s | 5.16 s | 26.47 s | 5.73 s |

Before, `perf` put 52% (locals_) and 54% (branchy) of the binary's samples at
N = 4000 in `ir::load` itself, where the function is inlined. Peak memory
and verdicts are the same before and after (131 MB and 178 MB at 8000).

## What changed

The analysis now groups the local's markers and accesses by block, sorted by
their order in the block, and reads only those. A first version kept the one
forward search (blocks the local may be dead at the start of) and fixed
`locals_` only: on `branchy` a block-scoped local's death still flowed
through every later block, a quarter of the samples in the set insert, and
the time still grew 2.7 times per doubling. So a backward search runs next
to it, a step of each in turn: the blocks that an access may follow with no
marker between. Each alone gives the full answer, so the first to run out of
blocks settles it. A local that dies where the function returns ends the
forward one at once; a block-scoped one ends the backward one at its
`lifetime.start`. The deref checks that keep the marked locals in memory are
now put in after the function's locals are all analysed, because a call put
in a block makes LLVM number that block again for the next `comesBefore`.

The result is meant to be the same on every function. Checked by comparing
the IR after loading (`--dump-ir-only`, first RUN line, temporary paths and
times removed) between the binary before and after: all 2,162 C tests of
tests/vereda and 400 picked at random from tests/esbmc. 2,484 gave the same
IR, none differed; the other 78 print no IR on stdout (compile errors,
rejected flags, `--dump-dir`). 30 generated programs with nested scopes,
pointers that outlive them, gotos and loops (20 of them with a marked local)
also gave the same IR.

## What is left

`locals_` still grows about 3 times from 4000 to 8000. With this change 59%
of the samples at 8000 are in `DominatorTree::dominates`, called from
`writtenBeforeRead` (src/ir/load.cpp), which asks for each load of a local
whether some store dominates it: loads times stores of one local, here the
24,000 of each of the accumulator `s`.

Follow-up issues: #1245 (its second item: after this change 59% of the samples
on the `locals_` probe at N = 8000 are in `DominatorTree::dominates`, called
from `writtenBeforeRead`, loads times stores of one local).
