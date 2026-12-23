# Bounded changes in private array reductions

The exact reduction in #2505 requires the same change at every store.
In the brs and ms families the suffix changes can differ, and a first
store can reset the accumulator. Their bounds only require an upper
limit on each change.

Keep the exact proof first. On failure, take an arbitrary cell value x
and an arbitrary noninitial iteration. Ask the solver to prove that
the modular difference next - x has a clear sign bit. Grow a low-bit
mask until it covers that difference, then bisect to find a tighter
proved upper bound U. If the check fails, unroll normally. Re-evaluate
the first store with the actual initial cell to obtain F.

For n positive updates every reachable value is F + d modulo the cell
width for some unsigned d at most (n - 1) * U. The product uses the
sum of the counter and cell widths to prevent a wrapping upper bound.
Even if the sum of changes wraps, its residue is no larger than the
mathematical sum. Use independent choices of d for the representative
iteration and exit. Zero updates preserve the old cell. The representative
executes the checked body with the same isolation requirements as #2505.

Only a complete sequential incremental unreach-call induction base may
prove safety this way. The solver must discharge all property, coverage
and unwinding obligations. Otherwise discard the entire walk and restart
the same bound with the exact implementation before reporting a violation,
recording candidate evidence or resuming. An interval can admit spurious
failures. The interval regression exercises exactly that case.

## Measurements

Ran all 95 array-invariants rows through the wrapper with the task
architecture and property, incremental BMC and k-induction, 60 seconds
per task. The host was shared. Times sum wall seconds for solved rows.

| Build | Correct | Wrong | Timeouts | Solved seconds |
| --- | ---: | ---: | ---: | ---: |
| ee9b7d23c | 28 | 0 | 67 | 11.52 |
| Bounded changes | 38 | 0 | 57 | 21.02 |

All 28 previous proofs remain. The ten new proofs are brs1 through brs5
and ms1 through ms5 in 0.37 to 1.14 seconds each. The ten additional
false twins all failed verification correctly in 0.57 to 1.13 seconds.
The focused induction, summary, array and reduction CTest selection took
512.09 seconds, with 3,612 passing, 299 skipped and no failures. Added
32-bit and 64-bit coverage for reset, zero trips, spurious failure and
real failure.

Follow-up issues: #1736
