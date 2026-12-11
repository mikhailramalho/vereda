# Incremental address vacancy summary (#1255)

The starting binary is the worktree HEAD 0df2fbfc, including the unmerged
#1222 lifetime-bound change. The original scan visited every old object;
`deadAt` already avoided reading beyond `deadThrough`, but the loop still
visited those IDs. Rejecting undersized candidates before `ensureLayout`
and bounding the loop is safe, but did not remove the probe's repeated
per-object terms. That first implementation was measured and replaced.

## State and invariants

Keep the lifetime array and `deadThrough`. Add two persistent SMT arrays to
State, indexed by the physical starting address:

* `freedCapacity[a]` is the largest size ever freed at a, plus one, or zero
  if no block was freed there. Its element width is pointer width plus one,
  so both a freed zero-sized object and the largest representable size work.
* `heapLive[a]` counts existing, live heap objects starting at a. Allocation
  increments it only under the allocation's existence guard. A lifetime
  store changes it only for candidate IDs whose lifetime actually changes.

Allocation reads these two arrays at its fresh symbolic base. Reuse holds
exactly when the recorded capacity is at least requested size plus one and
the live count is zero. The alignment and non-wrapping fresh-layout rules
remain in the layout constraint. Heap allocations taking part in reuse bind
their layout immediately, because the live-count summary observes their
starts. This trades deferred layouts for a constant number of terms per
allocation, without observing every earlier heap object's base again.

The transition reads the old lifetime bound before raising `deadThrough`
for the new store. Raising it earlier would hide the fact that a newly
freed ID was fresh in the old state, reintroducing #1222's unnecessary reads.

Free extends the summary using only `Memory::candidates(p)`, not the old
heap table. It skips invalid IDs, non-heap candidates and equality predicates that fold
to false. These IDs also raise `deadThrough` as before. Each guarded free
preserves its object equality condition in the summary stores. No path's
free is discarded because another path did not free that object.

Copies share the arrays. Both pairwise join paths select their arrays with
the same guard as the lifetime array. Grouped joins require both summaries
to match, otherwise they use the pairwise join. Object rollback needs no
new global cache invalidation: the summaries live in the restored State.

## Why the summary is exact

On a valid execution, every freed non-null pointer chooses an existing
heap object. Its capacity is recorded at that object's actual base. Where
no object is live at that base, every existing object ever placed there is
dead. Thus a sufficiently large historically freed object is a sufficiently
large dead candidate. Conversely, every dead candidate was recorded by a
lifetime store, and a live taker makes the live count nonzero. This gives
the old disjunction's reusable starts without rebuilding its clauses.
The global ordered layout ensures that unrelated fresh starts are disjoint;
only a permitted reuse can introduce a shared start.

The capacity must be the historical maximum. Replacing a freed large block
by a smaller block must not erase the large block's offer when the smaller
block is later freed. The live summary must change on lifetime transitions,
not on every free: re-freeing an old handle after another allocation has
taken its address must not release that live allocation's start. Counting
also preserves heap lifetime restarts through the public `setLive` API.

The old root/taker graph was used for this scan and for an early exit in
integer-to-pointer conversion. It is removed. With address reuse enabled,
a heap object no longer terminates that conversion's search: the latest
existing object at a shared address still wins, as before. Static and stack
objects retain the early exit.

No malloc-success assumption, alias heuristic, solver budget increase or
time-based strategy is introduced. Outside address-reuse mode the new
summaries remain constant and allocation/lifetime behavior is unchanged.

## Measurements and validation

The reconstructed `reuse2` probe compares two heap addresses, then executes
N allocations, stores and frees. It frees the two comparison objects at exit:

```c
#include <stdlib.h>
#include <stdint.h>
int main(void) {
  int *q = malloc(8), *r = malloc(8);
  if ((uintptr_t)q == (uintptr_t)r) { free(q); free(r); return 0; }
  for (int i = 0; i < N; ++i) {
    int *p = malloc(8);
    if (!p) return 0;
    *p = i;
    free(p);
  }
  free(q); free(r);
  return 0;
}
```

Run via `vereda.py --bin <binary> --clang <LLVM23>/bin/clang reuse2.c -DN=N
--unwind 100000 --no-unwinding-assertions`, LP64. Measurements overlap other
work on the development host and are guides, not thresholds.

| N | Starting walk / solve (s) | Cached walk / solve (s) |
|---:|---:|---:|
| 100 | 0.296 / 6.794 | 0.228 / 0.290 |
| 200 | 1.348 / 44.152 | 0.916 / 0.597 |
| 400 | 3.970 / 308.311 | 2.646 / 1.452 |
| 800 | over 600 s | 7.400 / 5.594 |

All completed runs are SUCCESSFUL; the starting binary's N=800 run was
stopped at 600 s. Byte-cache joins remain separate
work (#1221), so removing the allocation scan does not make the whole walk
linear.

An instrumented copy of the starting source, compiled at the same -O2,
measured N=100: 102 allocation calls, 5,148 eligible old-object visits,
230.1 ms total in allocate out of 408 ms walking. Its lifetime reads took
40.5 ms and ensureLayout took 0.210 ms. The remaining 189.4 ms is term
construction and root/taker traversal. Repeated ensureLayout calls mostly
return immediately; eliminating only those calls would miss the main cost.
The instrumented copy is separate from both sweep binaries. DWARF perf
recordings did not finalize before their caps; the usable sampling capture
covers the solver, so the allocation breakdown uses instrumentation.

`memory_reuse_candidates.cpp` passes with both libraries at both pointer
widths. It checks undersized and zero-sized offers, guarded and aliased frees,
fast and differing-byte-cache pairwise joins, grouped joins, live takers,
repeated frees, capacity preservation across smaller occupants, snapshots
and heap lifetime restarts. It also covers an out-of-table provenance ID:
invalid IDs may still reach the lifetime store, but cannot index the object
table or add a vacancy. Queries check SAT/UNSAT, not internal term shapes.
The existing reuse/lifetime selection passes all 18 registered checks.

`mem_reuse_candidate_false.c` is FAILED with both binaries in ILP32 and LP64.
It reaches the defined reach_error function when malloc returns an earlier
freed address; asserting universal address distinctness would be wrong.
Native clang -O0 -g -fsanitize=address,undefined reaches its expected abort
(exit 134), with `ASAN_OPTIONS=detect_leaks=0:quarantine_size_mb=0:
thread_local_quarantine_size_kb=0`. Disabling quarantine lets ASan's allocator
exercise immediate reuse. ASan and UBSan remain active. The N=800 probe exits
0 under ASan+UBSan with leak detection disabled for this environment.

A task sweep found an unchecked candidate ID in the new summary update on
coreutils inputs; the bounds check and unit case above fix it.

Follow-up issues: the byte-cache joins that keep the walk superlinear are #1221.
