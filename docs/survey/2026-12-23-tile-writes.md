# Contiguous array writes per iteration

The array survey in #2505 identified 18 potential rows for tiled writes.
The single-cell frame rejected two stores to distinct addresses even when
each iteration writes an entire contiguous tile. ScalarEvolution also
missed some inclusive trip counts. For a signed unit counter bounded by an
invariant signed quotient with positive divisor greater than one, the
quotient is strictly below the largest signed value. The inclusive loop
therefore takes max(start, quotient + 1) - start iterations without
wrapping the counter.

The walker proposes byte offsets by substituting iteration zero. It then
checks every active address and full coverage of every lane at an
arbitrary reachable iteration. The stores must be to one flat object,
aligned and of the same power-of-two width of at least two bytes. Reads
rule out this transformation. The representative iteration keeps its
checks. The memory lambda selects the last active store to the queried
lane in program order. If the address wraps, it uses the last ordinal
congruent to the queried cell modulo the number of cells in the address
space. That period fits in a pointer-width count because the lane has at
least two bytes. The ordinary frame proof remains available on rejection.

## Measurements

The 95 rows from the array-invariants brief ran with the wrapper,
k-induction, incremental BMC, unlimited k steps, each task's data model
and property, and a 60 second limit. Ten workers shared CPUs 20–29 with
other builds and tests. Times include timeouts and are summed wall times.

| Build | Correct | Wrong | Timeout | Seconds |
|---|---:|---:|---:|---:|
| ee9b7d23c | 28 | 0 | 67 | 4056.94 |
| Tiled writes | 39 | 0 | 56 | 3472.15 |

All 28 previous proofs remain. The additional proofs are pr2 through pr5,
pnr2 through pnr4, nr3 through nr5 for reachability, and
array_tripl_access_init_const. The pnr5 timeout became a proof in 29.29 s
on a separate rerun with less CPU contention, excluded from the table.
The nested nr proofs use existing inner loop handling. Loops reading the
destination and the two no-overflow rows still require other proofs.

The two widths of the positive guarded-lane test, the failed assertion
inside the representative iteration and the conditional hole all passed,
as did the frame-admission unit test. The existing two-field test now
expects one summary with a single unwind. The 56 focused array, frame and
nested loop regressions passed in 27.72 seconds.
The full Vereda label completed 9654 tests in 1460.20 seconds with
9527 passing, 127 skipped and no failures.

A separate aliasing control failed as expected at both pointer widths.
A local unreach-call IR probe wrote two lanes for 536870913 iterations
on i386. This tests the walker's modular addresses with access checks
disabled. It proved that the first two cells came from the final iteration
and the next cell from iteration one, and rejected the stale first value.
It does not establish memory safety of that probe.

Follow-up issues: none
