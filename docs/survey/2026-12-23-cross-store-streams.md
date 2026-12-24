# Inferring array streams across store instructions

Two stores can exchange directions. For example, at iteration i write j
and 15 - j, where j is i on odd iterations and 15 - i otherwise. The
first instruction visits 15, 1, 13, 3 and the second 0, 14, 2, 12. A
step inferred independently for each instruction misses both logical
runs. Removing the opposing proof without another inference rule lost
16 previously summarized tests, including eight real failures.

## Inference and proof

Keep the direct assignment first. When it misses, pair destinations by
unsigned rank across iterations zero and one. Omit provably inactive
samples and duplicate terms. A short run or address wrap can leave a
rank stationary under some inputs. Seek a constant step where that
rank moves. The samples only propose candidates. They can come from
iterations that never execute.

For complete affine runs, prove both inclusions at an arbitrary iteration.
Every enabled store must hit one of the proposed destinations. Each
destination must be covered by an enabled replacement, or by a touch
for a copy-only stream. The assignment can vary with the iteration and
the path. The representative still executes the checks and resolves
same-iteration stores in program order. A possible observation of an
earlier write precludes this proof.

Keep compact lowering for dense runs, modular selection otherwise,
and the separate moving-frontier proof. For incomplete runs the existing
final-writer test checks replacements and touches separately with their
real guards. If the proposals fail, ordinary walking remains available.
Symbolic sorting and checking the relation between stores and streams
can take quadratic work in the number of stores. They run only after
simpler assignments fail.

## Measurements

GCC Release and LLVM 23 on the combined tree of #2571 (99a922006) and
main b63fcd331, including #2570. Both pointer widths together yielded
204 finite cases. Explicit unrolling through bound 10 with summaries
disabled confirmed all expected verdicts. At unwind one the baseline
resolved 114 and the change resolved 200. The four output-read controls
still unrolled, producing the expected failures at bound 10. The new
proof retained the 16 cases lost by simply deleting the old proof.
Rotating groups of three, four and five stores accounted for 48 new
cases over dense and sparse destinations with constant and runtime
origins. The remaining cases included skipped writes, branches, duplicate
stores, checks, copies and variable counts.

An additional 32 cases exercised wraparound under unreach-call, including
runtime counts and changing directions. The baseline resolved 28, the
change all 32. These check the verifier's modular address semantics.
They do not imply defined out-of-bounds behavior in C. A trial that
relied on the full final-writer query for every exchanged group took
3.7 seconds of walk time on one 64-bit wrapped case. With the
per-iteration proof this fell to 0.096 seconds in the median of three.

At unwind one the 95 array-invariants rows gave the same 74 expected
answers and 21 unwinding failures. Incremental k-induction with step
two, unlimited steps, 4 GiB and a 60 second measurement limit per row
gave the same 91 expected answers and four timeouts. Both timed out
on array_init_var_plus_ind and its 2 and 3 variants, and array_tiling_poly6.

Three incremental pairs per task alternated build order on a fixed
core per pair. Median wall seconds include compilation.

| Task | Baseline | Change |
|---|---:|---:|
| tcpy | 1.812 | 0.510 |
| array_tiling_tcpy | 7.817 | 0.809 |
| rewnifrev | 0.710 | 0.709 |
| pnr5 | 19.027 | 19.230 |

At unwind one the rewnifrev, pnr5 and mbpr5 SMT dumps were byte-identical.
The focused CTest selection had 1,071 passes, 125 skips and zero failures.

Follow-up issues: none
