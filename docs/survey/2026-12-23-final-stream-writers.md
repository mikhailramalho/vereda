# Proving coverage of the final writer

The stream fallback runs after the dense tile, opposing and moving
frontier proofs. Keep those proofs. A modular tile can recover a previous
replacement across self-copies, and a moving frontier may have a much
simpler read formula. In a separate diagnostic build of b8f4880d,
forcing runtime-origin stream selection on rewnifrev took 48.68 seconds
at unwind one. The original frontier proof took 0.63 seconds.

## Runtime origins

A stream's origin is its offset at iteration zero and may depend on
program inputs. When a conversion hides the constant difference between
the first two offsets, ask whether the step has a single value under the
store guard. This supplies a proposal only. Either sample may describe
an iteration where that store never executes. The proof checks the
actual guarded offsets at their original bit widths.

A widened index can lose its LLVM recurrence and have no constant start.
In this case propose the concrete object alone, then check every store
before summarising. A negative stride larger than a cell can use the
same proof for multiple writes. Single descending stores remain outside
the direct affine shortcut.

## Coverage

First try the existing proof that every enabled write can recover its
iteration from the destination. If that fails, choose one symbolic
offset x and form W(k,x), the disjunction of the actual guarded stores
to x at iteration k. Apply the same selector used by memory to x.
Require that every W(k,x) implies a hit at some selected iteration
j at least as large as k. The selector only accepts candidates within
the trip count for which W(j,x) holds. Taking k to be the last actual
write forces j to equal k. Cells with no write cannot produce a hit.

The representative still resolves ties in program order and checks
every intermediate access and assertion. All writes must be full,
aligned cells in one flat object. A possible read of that object, a
filter, or unproved coverage prevents this plan. Written data and
provenance therefore change on exactly the cells that were touched.
An omitted write cannot depend on a later store merely having the
right address. The later store must also be enabled.

## Measurements

Baseline 37c5ddac8 and the candidate used GCC Release and LLVM 23.
The differential run compared the six new tests and 18 generated
programs at both pointer widths against main with array summarisation
disabled and unwind 22. The generated loops used runtime bases 0 to 12,
16 iterations, strides of two, three or four cells, and a repeated
midpoint, fixed tail or reverse midpoint store before the final stream.
Each configuration had a correct and a deliberately incorrect assertion.

All 48 verdicts agreed. At unwind one the new build summarised 42
cases (22 safe and 20 failing) where the baseline hit an unwinding
assertion. Six cases involving a skipped replacement, a possible alias
or a wrapped index still used ordinary unrolling. The focused array,
summary, tile, frontier, opposing and field-stride CTests had 514 passes,
10 skips and no failures.

The array-invariants brief has 95 rows. Paired incremental BMC with
k-induction, unlimited steps and a step factor of two used 60 seconds
and 4 GiB per row, alternating build order on eight workers. Both builds
returned 91 correct verdicts, no wrong verdicts and four timeouts
(the three array_init_var_plus_ind cases and array_tiling_poly6).
Summed wall times including compilation were 325.89 s on main and
324.44 s on the candidate. The largest increase was array_tiling_tcpy
at 6.11 to 7.82 s. An isolated repeat took 5.93 s on each build.

At -m32 --unwind 1 --property unreach-call, rewnifrev produced
byte-identical SMT on both builds. Median verifier times over three
pairs were 0.624 s on main and 0.620 s on the candidate. The measured
gain here is wider summary coverage on the differential cases.

Follow-up issues: none
