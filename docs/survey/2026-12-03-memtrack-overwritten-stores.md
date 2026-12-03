# valid-memtrack: stores that later stores wrote over (#764)

`Memory::pointers` walks the shared provenance arrays and counts every store
in them as holding the pointer it stored, so `g[n] = x; g[n] = 0;` at a
symbolic `n` kept `x` held and valid-memtrack answered TRUE. #784 handled a
store whose byte became known again at a constant key; this one handles a
store at the same symbolic index as a newer store.

Before the walk, `Memory::overwritten` goes once over the stores and choices
below the arrays, newest first, carrying the indices the stores above wrote
on every path from the top: a store at one of them is skipped, and a choice
(a join) passes on the indices written on all its sides. An index is the
store's index term, a byte address, so two stores match only when they write
the same byte by the same term; that misses writes that are equal but built
differently, which only keeps more stores counted. Each path follows up to
1,024 indices, so that joins copy little. Arrays reached through a copy
between objects (`provBelow`) are walked as before.

The tests `memtrack_symbolic_overwritten_false` (TRUE before) and
`memtrack_symbolic_overwritten_one_side`, which stays TRUE because the store
is written over on one side of a branch only, check both rules; the second
answers FALSE_MEMTRACK if a join keeps the indices of either side instead.
On the 345 valid-memsafety tasks of the #764 sample (60 s, on top of #784) no
verdict changed but `memleaks_test17_1-1`, which finished in 54 s instead of
timing out at 60 s, as it does on the box in 17 s.
