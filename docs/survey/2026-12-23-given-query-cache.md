# Reuse identical guarded simplification queries

The branches of an if-then-else term repeatedly ask `Terms::given` to
simplify the same subexpression under the same guard and polarity.
I tried retaining the completed nodes visited by `assumed`. Keeping
the most recent guard per side missed most repeats. In the first
400,000 eligible queries on vmwgfx main2 only 30,111 reused that guard.
Keeping every guard's subterms increased memory, made github_939
slower and changed the terms built on sgi-gru. A memoized inner node
costs nothing against a new query's traversal budget, so the walk may
now visit different operands.

Instead reuse a result only when the entire query repeats. Every such
query starts at the same budget, so a result from a truncated walk
never stands in for a subterm reached with a different budget.
An uncached query still gets fresh range scratch. A hit clears scratch
as well, preserving the invalidation observed by other users of the
term builder. The cache bypasses product-width preservation and
deferred Boolean joins. Global bounds, array read mode, pinned reads
and constraint rollback invalidate it.

The direct-mapped table grows with the term arena up to 2 MiB.
A collision only causes a fresh walk. In CPU-timed query traces on
c8c843f88, identical calls accounted for 19.3% of time in the inner
simplification on sgi-gru and 17.7% on vmwgfx main2. Simulating
8,192 slots on these traces covered 8.6% and 8.9%, while 65,536
slots covered 16.5% and 16.0%. These figures estimate reuse, not
end-to-end time saved. The hash used in the simulation differed
from the production hash.

## Measurements

The comparison used GCC Release, LLVM 23.1.6, Bitwuzla and the
same physical CPU per paired task. At unwind 63 with ILP32 and
valid-memsafety, array-realloc-2 and array-realloc-3 gave identical
SMT-LIB output before and after. Three github_939 runs per binary
gave median walk times of 3.445 and 3.313 seconds, with the expected
FAILED each time.

For the long driver walks I instrumented a single binary to log CPU
time and term count every 50,000 calls that reached the simplification.
The control path bypassed the new cache. Each pair ran on the same
logical CPU with both orders represented. At 100,000 eligible calls
the median of three runs per variant gave the following totals.

| Case | Control CPU s | Reuse CPU s | Entries in both | Median hits |
| --- | ---: | ---: | ---: | ---: |
| sgi-gru | 6.299 | 5.991 | 279,041 | 13,318 |
| vmwgfx main2 | 7.137 | 6.843 | 459,276 | 14,859 |

These are walk prefixes including startup and, on sgi-gru, the first
solve. I used LP64 unreach-call on the ldv-linux-4.2-rc1 sgi-gru
entry point with incremental BMC through k=3, and unwind 1 without
unwinding assertions on ldv-consumption vmwgfx main2 and
ldv-linux-3.4-simple vmwgfx main3. On main3 three uninstrumented
runs per build gave median full walks of 21.909 and 20.884 seconds,
with median peak memory at walk completion of 994 and 999 MB.
The host was shared during these measurements. The timing changes
are modest and do not establish any additional verdict.

A longer run of the same instrumented comparison found a large
cluster of repeated queries later in the k=2 walk on sgi-gru.
This pair ran concurrently on separate CPUs, recording peak RSS.
At the last common checkpoint of 1,750,000 calls, CPU time was
146.10 versus 69.02 seconds, both with 2,158,787 entries. The cache
answered 839,019 queries. Peak RSS there was 734 versus 745 MiB.
At the 165 second wall limit both builds were still walking k=2.
The cached build passed 2,400,000 calls versus 1,750,000 and its
peak RSS had climbed to 1,271 versus 798 MiB. The difference at
timeout includes the extra work reached. This comparison gives
no estimate of the speedup for the entire task.

The SMT dumps matched on github_939 at k=1, incremental-26 through
k=8 and the first ten bounds of 32_floppy. All three tests gave
their expected FAILED in local runs. Solver timings on this shared
host varied widely. On the first completed 32_floppy pair wall time
rose from 53 to 75 seconds, despite the same k=1 solver input.
A quieter rerun pinned both builds to the same CPU and took 40.44
seconds each, with solve times of 36.380 and 36.445 seconds.

Follow-up issues: none
