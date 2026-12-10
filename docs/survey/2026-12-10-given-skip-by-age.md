# Terms::given skips values no bound can reach

Recorded 2026-12-10.

`Terms::given` rebuilds an ite's arm under the bounds `narrow` finds in the
ite's condition, with an `assuming` walk of up to 64 nodes. #1248 found that on
its `given` probe (K branches on `c < 100 + j`, each adding `c` to M fields of
a global struct, 80 iterations, `--unwind 81`) the walk never changed an arm
(#1344). Timed inside `given`, the walk is half of the walk time on that probe
(0.28 s of 0.52 s at M = 32, 0.55 s of 1.02 s at M = 64); `perf`'s LBR stacks
showed it as 6-8% because they cut off the deep recursion. Of 35,430 walks at
M = 32, none found a bound for any term it looked at.

## Why it walks

The walk asks for a bound only through `decided`, on the comparisons and
overflow tests it meets and on the equalities it builds for a select's index,
and those queries look only at terms below the comparison. A bound on a term
the arm's comparisons do not hold never applies. Here the condition bounds the
new `c`, and the arm's comparisons are those of earlier iterations, over
earlier symbols.

A bloom summary of the symbols below each node, as the issue suggested, does
not work: each field holds every earlier `c`, 80 symbols over 64 bits, and
the summary skipped no walk.

## The fix

Terms are hash-consed and built bottom up, so a node is younger than every
node below it, and a symbol is younger than every node made before it.
`youngestDecision(e)` gives the entry index of the youngest comparison or
overflow test at or below e, computed once per node and kept in the padding of
the `nodes` map's buckets (the map's value was a `uint32_t` next to an 8-byte
key). A select counts as younger than everything: the walk compares its index
with an equality built on the spot, which could fold into a term the condition
bounds. Symbols record the number of entries when they were made, in the
padding of the `symbols` map. When every term the condition bounds is younger
than e's youngest comparison, no query of the walk can meet one, and `given`
returns e without walking.

This is exact under the premise the existing `noBounds` shortcut already
relies on: a walk in which no bound applies gives e back. To check it, a build
that walked anyway on every skip and logged any walk that found a bound or
changed its value ran the whole Vereda suite: in 1,071 runs that skipped
walks, at least 150,062 skips, none did. 200 sampled tests give the same
`--dump-smt-only` output byte for byte, base against this change (one prints
a temporary file name with `--dump-ir-too`, which differs between any two
runs), and so do the probes and 32_floppy at `--unwind 1`.

## Numbers

One core, base and change taking turns, three runs each.

| given probe, `--unwind 81` | walk before | walk after | peak memory before | after |
|---|---|---|---|---|
| M = 32 | 0.50-0.53 s | 0.25-0.27 s | 58 MB | 58 MB |
| M = 64 | 1.02-1.05 s | 0.51-0.59 s | 79 MB | 79 MB |
| M = 128 | 2.02-2.13 s | 1.07-1.10 s | 115 MB | 111 MB |

At M = 32, 32,768 or more of the 35,430 walks are skipped.

The user's trackers, where `given` is not where the time goes: 32_floppy's
first-bound walk (which runs the SAT solver) takes 99.8-100.0 billion
instructions and 53.9-54.8 billion cycles both ways. Its peak memory at
`--max-k-step 1 --dump-smt-only` is 608.8-610.9 MB against 589.6-608.9 MB
(medians 609.3 and 608.4 MB, six runs each); the maps' layout is unchanged,
and a variant that also cleared the range scratch on a skip spread the same
way (606.6-610.5 MB), so this looks like allocator noise, but it was not
pinned down. 27_exStbFb's walk up to bound 8 takes 18.2-18.4 billion cycles
both ways at 164.5-164.6 MB; the whole run is 64.1-66.6 s against 65.3-65.6 s,
at 815-825 MB against 818-826 MB, with the same verdict.

## Tests

No new test: the change gives every formula it gave before. All 3,715 tests
of the Vereda suite pass (5 skipped: KNOWNBUG).

Follow-up issues: none filed. `given` can run while a query under another
path's facts is in progress (a comparison built inside `decided` can push
through an ite and call `given`), and its walk then clears that query's range
cache and budgets and fills the cache with ranges under the condition's
bounds; whether that query then reads them was not checked.
