# What is left of the obj probe's cost (#1265)

Recorded 2026-12-10.

After #1261 the obj probe of #1226 (N four-byte globals behind a table of their
addresses, eight loads at nondet indices, `scratch/obj_N_8.c` as generated
there, default flags) still grew 2 to 4 times per doubling of N. #1265 named
two causes: the data reads, which select four bytes at a choice of N pointers
from an array of 4N stores, and the eight null checks that stay at N = 64 and
128. Both fold exactly, but neither is what grows: the formula's layout
constraints for the globals are.

Measured on main at 4e10a8a4 (the base) on the loaded main machine, one core,
the binary run on the kept IR. Instructions are user instructions of the whole
run, from `perf stat`, which vary by less than 1% between runs, unlike the
solve time; peak memory in MB.

| N | base | base, no layout | both folds | both, no layout | null fold only |
|---:|---:|---:|---:|---:|---:|
| 16 | 0.24G (48) | 0.17G (44) | 0.30G (48) | 0.27G (44) | 0.23G (48) |
| 32 | 0.40G (54) | 0.26G (44) | 0.49G (56) | 0.48G (49) | 0.40G (54) |
| 64 | 1.02G (68) | 0.69G (50) | 1.00G (75) | 0.92G (59) | 1.68G (76) |
| 128 | 3.23G (107) | 1.27G (55) | 2.86G (140) | 1.80G (79) | 3.03G (113) |

Every run is VERIFICATION FAILED, as before.

## The null checks

Each check is `(= p null)` on the pointer read from the table, a chain of N
choices of constant pointers. `Terms::eq` folds a tree of constants against a
constant only to depth 32, so from N = 64 on the eight checks reach the
solver. Letting `Memory::isNull` settle a constant leaf of the choice itself,
however deep (a worklist as `Memory::size` has), folds them all: one check
remains at every N. The solver does not get faster: 1.68G instructions
against 1.02G at N = 64, 3.03G against 3.23G at N = 128, with more memory at
both. Not adopted.

## The data reads

A load through a choice of constant pointers can be the same choice of the
loads at each pointer; the bytes the state knows then stay where they are
instead of being flushed to the arrays and selected at the choice. With both
folds the formula holds no array at all: eight chains of N nondet values and
their sum. That gains 11% at N = 128 but costs a third more memory (140 MB
against 107 MB), and without the layout constraints it is slower than the
base (1.80G against 1.27G): the solver bit-blasts the eight chains up front,
where it instantiated the array reads only as the search needed them. Not
adopted.

## The layout constraints

Storing `&gk` in the table stores its address, so every global's base is laid
out (`Memory::ensureLayout`): N constraints, each that the base lies past the
previous object, does not overflow and is aligned. The load folds the base
away again (`ptr(k, base - base)`), and no other term of the formula names a
base. Built with the layout constraint left out (an experiment, not a change
to keep), the base takes 1.27G instead of 3.23G at N = 128 and 55 MB instead
of 107 MB. What the constraints add grows 0.07G, 0.14G, 0.33G, 1.96G for N = 16
to 128: most of the base's growth from 64 to 128 (3.2 times, against 1.8
without them) is the solver satisfying a chain of N constraints on 64-bit
bases that nothing else reads.

N = 256 is another regime. Its table is 2,048 bytes, past the 1,024-byte
budget of the table fold in `Memory::load`, so the pointer itself is read from
the arrays, 17 checks reach the solver, and the run passes 300 s with the
layout constraints and without them. Changing that budget needs the real
tasks measured first, as #1265 says; it was not touched here.

Leaving them out is not exact in general: with symbolic sizes, or several
objects near `PTRDIFF_MAX`, the layout can prune paths. When every object is
of constant size and the constraints name no symbol the rest of the formula
reads, they are satisfiable whenever the objects fit, which the walk can
decide. No code changes here, so the perf trackers were not measured.

Follow-up issues: none filed, as this work files no issues. Two are open:
keeping layout constraints out of the solver when no other term reads a base
and the objects have constant sizes and fit; and the N = 256 regime past the
table fold's budget, to measure on sv-benchmarks tasks before any change to
the budget.
