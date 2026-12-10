# Sizes of objects behind a pointer read from a table (#1237)

Measured on main at a6952a15, on the loaded main machine: read the numbers for growth
and ratios only.

The probe from #1237 fills a table `t[N]` with heap objects and then runs M updates
`t[i]->v++` at a nondet index, under
`--unwind 100000 --no-unwinding-assertions --no-summarize-array-loops`.

## What drove the solve time

The walk leaves three checks, all on the dereference: two out-of-bounds and one null.
No overflow check exists (the IR carries no trap), and `--ub-pointer-check=false`
brings the solve time to zero at every N. The stored values are not the cost: with the
checks off, the per-object choices of the updates never reach the solver.

`Memory::load` returns the table entry as a chain of N choices on the index, each arm a
pointer with a constant object ID. `Memory::size` split only a choice of two constants,
so for the chain it fell back to `select(sizes, object(p))`: one read of the `sizes`
array at a symbolic index per access (70 of the 76 selects at N = 4, M = 64).
Each bounds check then needs the solver's array reasoning over a chain of N IDs, and the
three checks join all M accesses. A read instead of an update (7.8 s), a store of a
constant (7.5 s) and a table of globals (6.4 s) cost the same as the update (7.8 s) at
N = 16, and a constant index costs nothing (0.04 s): the cost follows the pointer choice
in the bounds check, not the update.

## The change

`Memory::size` now walks every choice down to constant IDs (a worklist with a memo, as
`Memory::garbage` has) and returns the same choice of the objects' sizes. Equal sizes
fold, so the bounds check of a table of same-sized objects folds while the terms are
built. A constant ID that names no object (the integer provenance of a zero entry on the
path a failed malloc left) keeps its one row of the array. A leaf that is neither a
constant nor a choice keeps the old single read at the whole ID, so those formulas do
not change. The size is a function of the ID, so the result is exact.

Solve seconds, M = 64 (peak memory in MB for the whole run):

| N | base | head |
|---:|---:|---:|
| 4 | 0.57 (68) | 0.15 (54) |
| 8 | 3.9 (89) | 0.15 (64) |
| 16 | 7.8 (128) | 0.16 (75) |
| 32 | 28.0 (209) | 0.48 (104) |
| 64 | 108.6 (344) | 1.05 (168) |
| 128 | not run | 1.58 (288) |

With `--force-malloc-success` the base took 0.16, 0.87, 4.8 and 13.7 s for N = 4 to 32;
the head takes 0.000 s at each, as no check reaches the solver. The other variants at
N = 16: read 7.8 to 0.17 s, store 7.5 to 0.20 s, table of globals 6.4 to 0.006 s. All
verdicts are unchanged (SUCCESSFUL).

The same walk in `Memory::base` was tried on top and measured no difference (N = 4 to
64 at M = 64, and the slow cases below), so it was not kept.

## What remains

A second cost stays, and it needs a design decision. A table entry stored before the
null test (`t[i] = malloc(..); if (!t[i]) return 0;`) keeps the choice on
`malloc_succeeds`, and the join at clang's shared cleanup block adds the choice between
the paths that returned early. In the second loop the path condition settles all of
them, but `Memory::load` recovers only two leading choices whose condition the context
entails (#778 limited it on purpose, for 32_floppy). The context after the cleanup
join holds the later entries' conditions only under a negated disjunction, which
`Terms::entails` does not look through; that this is why they are missed was read off
the formula, not tested. Entries 0 and 1 come
out as plain pointers; each later one keeps `ite(malloc_succeeds#k, id, 0)` as its ID,
`ite(malloc_succeeds#k, 4, 0)` as its size and `select(bases, ite(..))` in its offset.
The checks then stay in the solver. That is cheap up to a point and then jumps:
at N = 32 the head solves M = 96 in 0.8 s and M = 112 in 20.3 s (565 MB), M = 128 in
23.6 s, while N = 16 at M = 256 takes 0.65 s and `--force-malloc-success` at N = 32,
M = 128 takes 0.000 s. The term counts grow linearly across the jump (18,394 to 20,122
`ite`, the same 110 selects), so the jump is inside the solver. Testing the pointer
before storing it (`q = malloc(..); if (!q) return 0; t[i] = q;`) does not help: the
head takes 0.12 and 0.15 s at N = 8 and 16 and 17.1 s (858 MB) at N = 32, where the
base took 1.7 and 7.2 s and did not finish in 120 s.

A design for it: settle the stored pointer, not each load. After a branch on
`p == null` whose pointer was loaded from (or just stored to) a known cell, the walker
could rewrite that cell under the branch's fact, so
the table holds `ptr(id, 0)` on the path where malloc succeeded and no load needs
recovery. A smaller step is to let `Terms::entails` look through `not (a or b)` as
`not a and not b`, which would let the existing recovery in `Memory::load` settle these
entries; it changes which choices #778's recovery folds, so 32_floppy and the uthash
task must be measured with it.

The walk now takes longer than the solver on this probe (N = 128, M = 64: about 9 s
outside the solver, 1.6 s in it) and grows faster than N; `Memory::candidates` is the suspect
named in the issue and is handled separately.

## Tests

`tests/vereda/mem_table_nondet_sizes_safe.c` and `_fail.c` update, through a pointer
read from a table at a nondet index, heap objects of two sizes, so the verdict depends
on the size chosen with the pointer; each runs with `-m32` and `-m64`. Base and head
agree on both. Natively under ASan and UBSan with six index sequences, the safe program
exits cleanly on all and the failing one reports a heap-buffer-overflow on every
sequence that reaches an even entry.

The Vereda suite: 3,679 scheduled, 3,674 passed, 5 skipped, none failed
(`vereda/out_of_memory` needs a `build` link in an out-of-tree build and passed with it).

Follow-up issues: #1253 (pointer cells that keep choices the path has settled, with the
two designs above), #1254 (walk time of this probe).

Later: CI's bench found that the choice over sizes costs the tracker
`tests/esbmc-unix2/27_exStbFb.c` dearly, at bound 8 278 s and 1,984 MB against
67 s and 841 MB, with a formula of about the same size (43 fewer reads of the
sizes array, 268 more ites). The objects there have symbolic sizes. So the
choice is now built only when every object's size is a constant; any other
pointer keeps its single read of the sizes array. The tracker then takes 70 s
and 799 MB, and the obj probe of #1226 keeps its gain (33 s to 0.73 s at
N = 128), but the table probe above, whose objects have nondet sizes, is back
at 26 s at N = 32. Getting that back without the tracker's cost is #1274.
