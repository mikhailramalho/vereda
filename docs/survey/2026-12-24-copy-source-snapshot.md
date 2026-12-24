# Sharing a range copy's source snapshot

After #2581, #2584 and #2585, the LP64 sgi-gru driver spent several
minutes between opaque calls 99 and 100 at k=3. A 2 ms CPU sampler
showed fixed-size copies reading through an earlier range copy. Each
destination partition had its own definition. Even for the same byte
displacement it dispatched again over the possible sources, rebuilding
conditional values and simplifying their guards. The first fixed copy in
this interval had 64 bytes, 279 possible sources and 276 destinations.

## Change

Keep the pre-copy state and the source reads together. Each destination
still checks its own guard and retains its own old bytes outside the
range. Inside the range all partitions use the same source plus the same
displacement. For a symbolic destination object, remember each requested
displacement in the snapshot. Read data and provenance independently
on demand. A concrete destination cannot benefit from cross-partition
reuse and skips this lookup. The memo lives with the definitions of that
one copy, including for overlapping copies and later source mutations.

A prototype counting both projections saw 267,264 hits in the first
270,000 lookups. In a separate trial, using lazy range copies for every
fixed copy with a symbolic source object made the first twelve copies
cheap but stalled before opaque call 77. I kept the original choice of
copy encoding.

## Measurements

I used LLVM 23.1.6 Release builds from 3fb9c6995. SV denotes the
SV-Benchmarks C directory.

```sh
python3 vereda-wrapper.py -p "$SV"/properties/unreach-call.prp --arch 64 \
  "$SV"/ldv-linux-4.2-rc1/*sgi-gru*.i --k-induction --incremental-bmc \
  --k-step 2 --max-k-step 3 --bin "$BIN" --clang "$CLANG"
```

Temporary diagnostics numbered graph constructions from the beginning of
the run, recorded retained terms and peak RSS, and timed slow provenance
reads. The control also sampled stacks from scalar miss 9,200. Wall
times vary under system load. At the start of graph 100 both builds had
17,036,472 retained terms. At graph 101 both had 17,061,272.

| Measurement | Main | Shared snapshot |
|---|---:|---:|
| End of graph 99 to start of graph 100, seconds | 348.67 | 156.93 |
| Peak RSS at graph 100, KiB | 3,372,672 | 3,372,100 |
| Graph 101 start to object 397, offset 165 inclusive, seconds | 355.92 | 14.65 |
| CPU seconds reading that byte | 8.737 | 0.118 |
| Retained terms added by that byte | 2,318 | 2,318 |

At 1,100 seconds the instrumented control was building graph 101.
The change completed that graph at 719.78 seconds and was building
graph 112 at the deadline. By the end of graph 111 it had retained
31,814,376 terms.

Separate clean runs with a 1,500-second deadline and 8 GiB address-space
limit both completed k=1 and timed out walking k=3. Neither produced a
verdict. Peak RSS rose from 3,651,760 to 6,952,764 KiB at the deadline.
The gain here is faster traversal at matched progress. At a fixed time
the walk may reach much larger states.

The 32- and 64-bit native cases check pointer data and provenance in both
possible destinations after replacing the live source. The memory
regression selection passed 756 tests with two skips. The imported
selection covering copies, fills, realloc, memtrack and pointer arithmetic
passed 110 with 38 skips.

Follow-up issues: none.
