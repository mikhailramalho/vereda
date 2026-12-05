# Product ranges after unsigned narrowing

The original Actions comparison ran 25febe36 against ebbd4b6d with
SV-Benchmarks 55691fce, 60 CPU seconds, 6 GB and two assigned cores.
All selected sources, metadata and properties match the shared checkout
033f2a20. CI machine models differ, so these comparisons alone do not
isolate a source change. Exact archived executables reproduce the ps3
slowdown locally; local resource limits approximate CI cgroup accounting.

## Cause and bounded experiments

The prepared ps3 IR and every query through bound 511 match. At bound 513,
unsigned multiplication narrowing from #851 changes a wide product into
an extended narrow product. Signed bounds can recurse through a wide
multiply, but zero-extension obtains its interval from unsigned ranges.
The unsigned range builder previously handled products only when an
operand was constant. A product of two varying values therefore lost its
numeric interval and became the whole narrow bit-width interval.

At y <= 512, 2*y*y*y fits 31 bits. Losing its tighter upper bound makes
later subtraction checks survive, even though their operands cannot
cause signed overflow at this bound. The head has three checks at 513,
versus one unwinding check before narrowing. Its formula grows from
98,216 to 236,324 bytes. Subsequent queries consume the budget before
reaching the real overflow at recursive bound 1025.

A same-configuration diagnostic build disabling only multiply narrowing
restores FALSE_OVERFLOW in 20.10 CPU seconds; unchanged head times out.
This establishes the cause without adopting that broad removal.

## Fix and scope

Keep narrowing and add a conservative unsigned interval for products of
two nonconstant operands. Endpoints are multiplied in unsigned __int128;
range inputs are at most 64 bits, so these products fit. The existing
range constructor rejects any result beyond the target width. The new
case uses stride one; the existing constant-product stride rule remains.

Known path bounds use the existing scratch cache, while context-free
bounds use the global cache. No new cache or solver policy is introduced.
The regression checks 32/64-bit square and cube bounds, two subsequent
signed-subtraction folds, wrapped 8/64-bit endpoint rejection, conservative
stride, nonzero lower endpoints and separation of two Known contexts
from globally unknown values. The strengthened test fails against the
unchanged current-main archive and passes with the fix.

## Current-main validation

The fix branch normally fast-forwarded to bf0c420e before applying the
reviewed patch. Baseline and head use the same LLVM 23.1.6 compiler,
RelWithDebInfo configuration and camada 0.27 dependencies; both model
bitcodes and the frontend are byte-identical. Focused tests pass 7/7.
The full own suite passes 2055 tests with three existing skips; 404 active
imported tests pass. Builds and tests finish before timed stages.

Final ps3 on this pair changes from a 67-second wall cutoff to
FALSE_OVERFLOW at bound 1025 in 23.85 CPU seconds. ps4 changes from a
60-CPU-second cutoff to FALSE_OVERFLOW at bound 217 in 58.13 CPU seconds.
The cutoff CPU/RSS values are censored, not used in ratios. These are
local limit comparisons, not reruns under BenchExec's exact cgroups.

The five original #851 watchlist cases completed with matching outcomes:
32_floppy FAILED, github_10063_heap bound-384 UNKNOWN, 11_cars SUCCESSFUL,
and lib_expf_false/lib_sinf_false FAILED. All ten runs completed. CPU
ratios were 0.9855 to 1.0112; the largest RSS ratio was 1.0412. These do
not establish a general speedup.

The historical 18-task screen completed after the initial PR publication.
All 36 runs completed without cutoffs or errors, with matching outcomes:
ten FAILED and eight SUCCESSFUL per binary. CPU totals were
1279.50/1281.29 seconds (descriptive only); the largest CPU increase on a
long case was 2.61%, and the largest RSS increase was 2.93%. No repository
margin or smaller diagnostic threshold was crossed. No repeat was needed.
Actual affinity matches the recorded core for every run. All source and
binary hashes still match the frozen manifest; no build or test overlapped
the measurements.

Evidence is retained in
/tmp/vereda-numeric-slowdowns-47447603301/current-main-interval/ and the
adjacent immutable causal/base/head tool directories. Censored CPU/RSS
values are excluded. The historical sources use the shared benchmark
checkout and match the frozen f3feef51 hashes.

Follow-up issues: #725 covers the remaining signed and width work.
