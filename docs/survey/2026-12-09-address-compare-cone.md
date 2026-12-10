# keepAddressCompares walked every comparison's whole data-flow cone

Recorded 2026-12-09.

Issue #1235 reported that IR preparation grows faster than the program on a
chain of integer comparisons, and blamed `keepAddressCompares` without a
profile. The probe is one `main` with `x = x*3 + y_i; if (x == k_i) c++;`
repeated N times, run with `--unwind 1`.

## Where the time went

`perf record` (LBR call graphs) on the binary at N = 8000, before the change:
`keepAddressCompares` took about 35% of the whole run (17% in
`SmallPtrSet::insert_imp_big` called from it, 9% in its own code, 8% in the
work list's `SmallVector::insert`), and `writtenBeforeRead` another 17%,
almost all in `DominatorTree::dominates`. The rest was the walk (the
encoder's `Terms::node`, `shapes`, `known`, `srange`), which grows linearly.
So the issue's guess was right, and there is a second quadratic cost beside
it.

For each `icmp`, the function walked back through binary operators, phis,
casts and selects looking for pointers converted to integers, with a fresh
`seen` set. In the probe the i-th comparison reaches the whole chain before
it, so the walk is quadratic, and it finds nothing: the program has no
`ptrtoint`.

## The change

`keepAddressCompares` now first collects, per function, the values a
`ptrtoint` flows into (forward over the same kinds of instruction, one pass),
skips a function with fewer than two `ptrtoint`, and keeps each comparison's
backward walk inside that set. A value outside it cannot lead back to a
`ptrtoint`, so the set of conversions kept is the same. The prepared IR
(`--dump-ir-only`) is byte-identical before and after on 725 compiled
programs of `tests/vereda` (every sixth test and the `mem_reuse_*` ones, at
`-m32` and `-m64`), 14 of which carry the `vereda.address-compares` flag.

This is a little more than the count the issue suggested: with the count
alone, one comparison of two addresses anywhere in a function would bring the
quadratic walk back for all its integer comparisons.

## Numbers

IR preparation time on a loaded machine, one core; verdict SUCCESSFUL in every
run, peak memory within 3% (80, 118, 183, 331 MB before; 80, 117, 188, 335 MB
after).

| N     | before  | after   |
|-------|---------|---------|
| 2000  | 0.79 s  | 0.44 s  |
| 4000  | 2.80 s  | 1.23 s  |
| 8000  | 9.91 s  | 3.01 s  |
| 16000 | 31.35 s | 10.19 s |

Growth per doubling: 3.5, 3.5, 3.2 before; 2.8, 2.5, 3.4 after. With two
`malloc` addresses compared at the top of the same `main` (two `ptrtoint`):
2.53 s to 1.03 s at N = 4000 and 8.79 s to 3.44 s at N = 8000.

Preparation is still quadratic after the change. The profile of the new binary
at N = 8000 puts 29% of the run in `writtenBeforeRead` (26% in
`DominatorTree::dominates`), and `keepAddressCompares` no longer shows.

## Not done

`writtenBeforeRead` (src/ir/load.cpp) asks, for each load of a scalar local,
whether any store to it dominates the load: loads times stores dominance
queries per local. The probe's `x` has N stores and 2N loads, `c` about as
many, so this is quadratic in the uses of one local. It runs before mem2reg
for every program (from the pass that gives uninitialised locals a nondet
value, and from `recurrentRegisterInput`). A fix would stop at the first
answer per block: a load is covered when a store precedes it in its own block,
or when some block holding a store strictly dominates the load's block, which
needs one query per load and block with a store, or one walk up the dominator
tree per load. It was left alone here because other work is touching that
part of the file.

Follow-up issues: `writtenBeforeRead` makes loads times stores dominance
queries per scalar local, quadratic on a local assigned and read N times in
one function (29% of the run on the `cmps` probe at N = 8000 after this
change); not filed yet.
