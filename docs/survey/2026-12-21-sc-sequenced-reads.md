# Sequenced SC reads and static alias regions

Last night's 60 s run timed out on most weaver tasks while still walking.
On popl20-three-array-sum (three workers summing heap arrays published by
main) the walk at bound 3 took 27 s, and 25 s of that was SAT solving
inside the walk: the admission checks in `finishThreads` ("invalid shared
heap access") query the whole SC formula, one access at a time. The
formula was small (2.3 MB at bound 3), so the walk did not build too many
terms; it built terms that are hard to solve.

## What grows

Counted in `sequentiallyConsistent` at bounds 1 to 4: 144, 248, 352, 456
memory byte events, all in one alias class. A worker reaches the arrays
through pointers it loads from globals, so their byte addresses are
symbolic, and one symbolic address puts every byte of every shared object
into the same class. Each read then gets a source clock and a comparison
with every store of every object (240 reads by 112 stores at bound 3),
including main's stores to `A`, `N` and the array cells, which all happen
before the spawn. The SMT equalities grew 2017, 5729, 11407, 19051.

## Change

Two exact narrowings of the read-from choices.

A read whose possible sources all precede it in one sequence takes the
last enabled aliasing one, or the initial value, as an if-then-else chain
without a source clock. The sources are the stores the choices would
consider, after the existing masks for stores overwritten by a later
known store (now computed for a cell's only store too). The sequence is
the foreign stores ordered before the read by the lifecycle edges,
followed by the reader's own earlier stores, with consecutive entries
ordered by program or lifecycle order, or written by one instruction at
provably different bytes. In every execution in which the read runs, the stores
of the chain that run do so in chain order before the read, so the last
enabled aliasing one is its source, as the general encoding requires.
A read with a concurrent store left among its candidates keeps the
general encoding.

The walker gives each memory event a region, the class of allocation
sites its address may point to under `analysis::PointsTo`, joining sets
that share a site. Events of different regions cannot alias and no longer
share a cell. If any access has no complete target set (a call's buffer,
an escaped pointer), all events keep the single unknown region, as
before. The snapshot encoding for a large symbolic class now applies to
the largest region instead of the single class.

## Measurements

Release build with debug info, LLVM 23.1.6, base `b65ec6354`. Walk only
(`--dump-smt-only`), `instructions:u` in billions; walk seconds are
noisy on a shared machine.

popl20-three-array-sum, unreach-call, `--unwind N`:

| N | base walk | head walk | base Ginsn | head Ginsn |
|---|---:|---:|---:|---:|
| 1 | 0.65 s | 0.30 s | 2.00 | 1.07 |
| 2 | 9.7 s | 2.2 s | 32.08 | 4.89 |
| 3 | 27.6 s | 18.3 s | 79.57 | 34.17 |
| 4 | 47.2 s | 22.7 s | 123.64 | 63.48 |

Synthetic scaling (one worker sums a heap array of nondet length that
main filled before the spawn, the shape of `tests/vereda/sc_sequenced_reads.c`),
`--unwind N`:

| N | base walk | head walk | base Ginsn | head Ginsn |
|---|---:|---:|---:|---:|
| 4 | 0.43 s | 0.21 s | 1.36 | 0.74 |
| 8 | 1.69 s | 0.57 s | 4.87 | 2.00 |
| 16 | 15.7 s | 3.9 s | 45.92 | 10.23 |
| 32 | > 120 s | 39.4 s | > 275 | 82.70 |

Measured separately, the sequenced reads gave most of the synthetic
gain (16: 23.9 s to 3.4 s) and the regions most of the gain on the task
(bound 3: 28 s, 23 s with either alone, 12 s with both).

SV-COMP wrapper, 60 s, ten weaver tasks from the timeout list: no verdict
changed (all still time out). On seven, head got further: base stopped at
bound 3 on popl20-three-array-sum and -min (memsafety),
popl20-more-array-sum2 and popl20-queue-add-3 (no-overflow) and
chl-word-subst (unreach-call), while head finished bound 3 and was walking
bound 7; popl20-bad-counter-queue2 reached bound 15 instead of 7, and on
popl20-three-array-max head reached the bound 3 solver while base was
still walking. unroll-5, parallel-parallel-sum-2 and loop-tiling-eq did
not move.

Programs without threads never reach the SC encoding; their formulas are
unchanged.

## Other leads

- `src/walker/walker.cpp` `finishThreads` `rejectInvalid`: each heap
  admission obligation is a separate SAT query over the whole formula;
  on the task above the first query takes most of the walk at every bound
  (17 s of 25 s at bound 3) and later ones 0.1 s to 13 s. Proving
  admission for accesses whose pointer is now a sequenced read could be
  done on the read's chain alone; expected gain: most of the remaining
  walk on these tasks.
- `src/concurrency/sc.cpp`: with regions, a region whose events all have
  constant addresses could still be cut into byte spans like the fully
  concrete case; today one symbolic access anywhere keeps every region
  byte-wise (4 events per 32-bit access). Expected gain: fewer events and
  read choices in the scalar globals' regions.
- `src/walker/walker.cpp` `threadAccess`: a worker reads `N` and the array
  pointer again in every iteration; each read makes 4 byte events with
  fresh symbols. Even sequenced, these become 4 chained equalities per
  iteration. Forwarding the value of a cell no thread writes after the
  first spawn (as main's prefix forwarding does) would remove them.
- The SC formula itself remains hard: a globals-only version of the task
  walks in 0.02 s but solves bound 4 in 68 s, so the weaver family stays
  solver-bound after the walk is fixed.

Follow-up issues: none
