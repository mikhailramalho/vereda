# The NUL of argv's strings as a fact at each read (#863)

PR #893 (2026-12-05-argument-string-lengths.md) gave each of main's
argument strings a nondet length `last + 1` and the constraint
`select(memory#0, (o, last)) == 0`. On the box, esbmc-unix2/27_exStbFb went
from 32 s of solving on main 25febe36 to past bench.py's limit (10 times
main's time, 320 s); CI measured 40 s against 128 s. The walk took the same
0.7 s.

## Why

The formula is not larger. At k = 8, main's and the branch's dumps are 1.82
and 1.81 MB, with the same 55 checks in 73 groups of the disjunction. What
changes is what the checks need. On main every argument was 4,096 bytes, so
a bounds check of a read at offset k of `argv[i]` holds as soon as k is
small. On the branch it holds only if the k bytes before it are not the NUL
at `last`: the solver has to find, for each read in strcmp, atoi, sscanf and
strstr over the arguments, that its index aliases `(o, last)`, through
reads at symbolic indices (offsets are `address - base` terms, objects come
from loaded pointers) and store chains. With the incremental solver, the
first query (a satisfiable disjunction of every check) cost about the same;
the slices that bisect for the lowest failing check, which must prove the
strcmp bounds checks, did not end.

Measured per group with Bitwuzla 0.11.1 on the dumped formula (main machine,
loaded, so ratios only): the groups of strcmp reads took 29 to 57 s on main
and 82 to 145 s on the branch. With every `last` forced to at least 64
they were back to main's times, and with the layout given constant sizes
again they did not change, so the cost is the NUL, not the symbolic sizes
in the layout.

## Change

`Memory::terminate` asserts the same constraint and records the offset and
the arrays it holds for. Each later read through the shared arrays whose
object is, or may be, such a string also gets the implied fact
`object(at) == o && offset(at) == last -> select(memory#0, at) == 0` at its
own index. The fact follows from the constraint, so nothing is gained or
lost in precision; where the read is at `memory#0` itself the fact names the
read's own term, and the bounds check is settled by bit-vector reasoning.

## Cost

Box, `box/perf --tests` against b-main-25febe36, three paired runs of
cb0b49e1 (median, then min-max):

| variant | 27_exStbFb solve | peak |
| --- | ---: | ---: |
| main | 31.48 s (31.22-31.51) | 809 MB (804-815) |
| PR #893 | past 320 s (one run) | |
| this change | 62.46 s (62.42-62.83) | 974 MB (951-976) |

esbmc/11_cars stayed at 7.7 s. bench.py still counts 27_exStbFb as a
regression (wall time 2.0 times main's, above its 1.5).

## Not adopted

Measured with the incremental solver on the main machine side by side with
main (k = 8 solve; main took 84 to 107 s in those runs) or on the box:

- The NUL as a store at `last` in arrays of the string's own (`Memory::own`):
  no answer in 900 s. The same with the constraint on the object's own
  arrays: the first query alone took 111 s against 50 s.
- The NUL as a lambda over the shared arrays (`Terms::lambda`, through
  `applyRange` with one byte): the strcmp groups took half as long, but the
  definition is instantiated at every read through stores in the program
  (1,087 here), and the first query did not end in 10 minutes.
- Per-byte constraints, `last == j -> byte j == 0` for every j below 4,096
  (36,864 of them) in place of the one constraint: the slow groups went from
  124 and 94 s to 86 and 84 s. Only 16 of them, added to it: 55 and 103 s.
- The fact for constant-object reads only: 300 s.
- In addition, `object == o -> size == last + 1` at each bounds check that
  may be on a string: the first query took 150 s and the run did not end in
  900 s. As an ite in the check's size instead: 65.6 s on the box, no better.
- In addition, the fact on the read's own term when no store since may have
  written the byte (walking the store and choice chain down to `memory#0`):
  the strcmp groups reached main's times, but on the box the test took
  170.8 s and 2.3 GB. Keeping only chains that fold to true, the first
  query did not end in 5 minutes on the main machine.
- 256 bytes at most, as ESBMC: past 320 s on the box, worse than 4,096.

Still twice main's time; the remaining cost is in reads of strings through
pointers loaded from memory and through store chains, where the fact is on
`memory#0` at the read's index and not on the read's own term. 

esbmc/github_10382 fails on the PR as on this change: envp now points to an
object, so its null check folds away and prints no passed line, which the
PR's survey lists as a follow-up.
