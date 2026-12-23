# Loop summaries for opposing writes

The array memory reductions survey identified two copies with opposite
strides. Both have a source array and a single destination. Each iteration
copies one element at each end of the remaining interval. The multiple
output rule would still have two distinct stores to the same object.
An ordinary tile requires adjacent lanes. A frontier proof requires a
write-only loop. The heap example also has a strict signed quotient bound
in the header, for which LLVM reports an unpredictable backedge count.

Extend the quotient trip calculation to strict signed comparisons. For a
unit induction and an invariant dividend divided by a positive constant
greater than one, the stop is the quotient itself. Use the greater of that
stop and the initial counter before subtracting the initial counter.

For a trip count T, prove that every iteration k writes exactly the cells
k and 2T−1−k of one flat destination, allowing multiple guarded stores to
each cell. No read may alias the destination. Check the guards and addresses
on the trial iteration, retain the representative walk and all its checks,
and use normal unrolling if any proof fails.

Address wrap matters for the ILP32 variable-length array. The two final
stores land at T−1 and T. Walking back from the final iteration, cell n
last occurred at the smaller of (T−1−n) and (n−T) modulo the address period
in cells. At least one distance is below T for every cell in the covered
range. Substitute that iteration in the existing tile selector, which
resolves the last matching store within the iteration. Comparing with
direct simulation for all power-of-two periods 2 through 256 and all
counts from one through three periods gave identical final writers.

## Results

The array-invariants matrix used the YAML property and architecture,
incremental BMC with k-induction, two CPUs per task and 60 seconds wall
time. Both runs included #2528 merged with main 7da19ffa1 at d3e074cf2.
The host was shared, so timings include contention.

| Build | TRUE | FALSE | Timeout | Wrong | Wall seconds summed |
|---|---:|---:|---:|---:|---:|
| Baseline | 64 | 1 | 30 | 0 | 1878.32 |
| Opposing writes | 66 | 1 | 28 | 0 | 1769.06 |

Only array-tiling/tcpy and array-cav19/array_tiling_tcpy changed. Both
went from timeout to TRUE at bound one in 2.91 and 9.86 seconds,
respectively. Flipping one bit in the forward copy gave FALSE for each.
The focused array and summary regressions passed 540 tests with 10 skips,
including two test executables rebuilt and rerun separately.

Built directly on #2528 at 38f7ba22c, both tasks also proved TRUE at
bound one in 2.35 and 7.52 seconds. All 69 opposing, tile, frontier and
frame regressions passed on this branch. New tests cover source-dependent
values, an in-loop assertion, an odd-length gap and an alias dependency
at 32 and 64 bits.

Follow-up issues: none.

## Scalar witness replay

The strict quotient rule also summarises the second scalar loop in
witness_carried_false. Both widths kept the FAILED verdict but lost the
violation sequence. Compact replay can recover the same target with a
fresh walk even when the original trace has no array ranges. Allow that
attempt for scalar-only traces with the existing eligibility and target
checks. An unsuccessful replay keeps the original witness refusal.

Against main 55f7a352f the witness, opposing, frame, tile and frontier
selection passed 324 tests with one skip. Both copy tasks still proved
TRUE at bound one.
