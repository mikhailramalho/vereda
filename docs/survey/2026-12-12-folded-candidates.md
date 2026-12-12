# Keeping folded base walks across failed candidates (#1660)

## What changed at #1554

On batchnorm_2_safe, the only newly inlined call is main's single call to
batchnorm. Its six pointer arguments refer to local arrays. Before expansion
main has no loop. The walker visits three successive outer loops in batchnorm
(mean, standard deviation, output), each with one inner loop. After expansion
the same three nests are reachable in main, with the bounds 2 and 4 substituted
for n and batch_size. The out-of-line definition remains in the module but
there is no second reachable copy. None of the loops has an array summary.

The decisive difference is in the candidate list. Both builds propose [0,5)
for the three inner j registers. After inlining, the single-index GEPs have
local bases with known sizes. The array index analysis also proposes [0,2)
for each outer i. This describes the access in the body but fails at the exit
visit of the header, where i equals 2. The walker checks candidates before
deciding whether an iteration can run past the incremental bound. Recording
that failed proposal incremented openClaims, stopping the folded walk even
though the exit test was concrete. That cut opened the inductive steps.

With ILP32, unreach-call, incremental BMC and k-induction, the 30 s comparison
gave the following times in seconds from the verifier logs.

| revision | k | base walk | base solve | step walks | completed step solves | outcome |
|---|---:|---:|---:|---:|---:|---|
| 2df7d5082 | 1 | .002 | 4.895 | 0 | 0 | complete base proof |
| 86be83bce | 1 | .001 | .114 | .040 | 25.126 | killed in solve 20 |
| patched | 1 | .002 | 4.899 | 0 | 0 | complete base proof |

A scratch build of 86be83bce logged the header, active inner transitions
and query group on each solve. Ten inner-cut retries add transitions for
the mean, variance and output loops. Dropping each of the three outer
candidates restarts dependent steps. With all three inner transitions and
no remaining outer candidate, the output step spends 5.615 s on the caller's
assertion alone. Retry eleven adds inner header candidates. At the deadline
the exact FP retry is still in group 0, the single property check, before
the separate candidate and unwinding groups. No second base bound is reached.

## Why the change is exact

Move the open-claim count from shared claim recording to the program claim
path. This still counts each non-false property or cut, including repeated
occurrences of one source check. Candidate claims still accumulate violations
over all visits, including the exit, and keep their evidence and rollback
handling. A refuted proposal cannot justify a proof. Its failure in the base
does not require a counterexample query before executing the next concrete
iteration. The same guard, explicit bounds and existing folded-unroll limits
still apply. No inlining rule, proof obligation or solver limit changed. A trial filter
that retained floating-point callees was discarded because the candidate
accounting explains the cut directly and also affects integer loops.

The new pair uses a two-element array and an inner sum. The second element
is 6. The caller checks against 6 or 7. Both must reach the caller in the
first base walk without an inductive step. The recursified array helpers
still produce two summaries and both original safe benchmarks prove at k = 1.
The avgpool sources were absent at 046405fd8, so the checks used unchanged
sources from 875015e4a outside the tracked tests. Both now finish in the
first base walk. This does not address the separate retirement problem
when a real inner cut remains (#1658).

## Sample

The revised local scope is 12 batchnorm, 12 linear, 96 poly and 100 other
neural-network YAMLs sampled with random.Random(16601) from the sorted
remainder. The other group is recursified_geo3-ll2 plus 40 YAMLs sampled
with random.Random(16602) from the sorted remaining recursified_* paths.
One property per file, preferring unreach-call over no-overflow where both
are present, gives 247 reachability and 14 overflow checks. All are ILP32,
including geo3-ll2 (no-overflow, expected false). Each run uses the same
front end, incremental BMC and k-induction, a 60 s kill limit and at most
two simultaneous verifiers on CPUs 60–69.

The supplied bd20445e2 binary predates #1554 and proves batchnorm_2 in
5.22 s. The main baseline here is the clean build of 046405fd8 (origin/main)
that reproduces the timeout. The parent comparison is restricted to main
timeouts and disagreements. Times include the front end for the sample.


The machine ran out of memory before the comparison finished. Remaining
runs used an 8 GiB address-space limit and one verifier at a time. Completed
measurements from before the interruption are retained. The shared benchmark directory gained
recursified_cohencu-ll_fixed.yml during the sweep, changing the sorted
population from 81 to 82 YAMLs. Recomputing the seed then selected different
recursified inputs between processes. Excluding that added YAML reproduces
all 40 original main inputs exactly. Comparisons
whose input differed from the main log were discarded and rerun using a
frozen manifest reconstructed from those logs. The full table below identifies
the actual sample and property. These local times span different machine
loads and memory restrictions and are guides only.

The unchanged base query for batchnorm_9 and batchnorm_10 times out in both
the parent and the patch. The poly_8_8_8 threshold cases time out on all
three revisions in the initial base solve. The geo3-ll2 parent finds overflow
at bound 3, whereas main and the patch time out solving the base. Those
base solver costs need separate work. They are not caused by the failed
candidate stopping folded base unrolling.

Both new tests use only a defined reach_error trap and have runs for each
data model. Native Clang with ASan and UBSan exits normally for the safe
test and takes the deliberate trap for the false test. LeakSanitizer process
inspection fails in the sandbox, so native validation disables leak detection.
The unchanged recursified tests and original two gained benchmarks retain
two array summaries and their bound-1 results on both data models.

The initial CTest halves passed 2,617 tests each with five skips at -j10
in 128.09 and 172.80 s. After the memory interruption, both halves were
repeated at -j6 under the 8 GiB address-space limit and 295 s kill limit.

```
-I 1,,2
100% tests passed, 0 tests failed out of 2617
Total Test time (real) = 252.72 sec
-I 2,,2
100% tests passed, 0 tests failed out of 2617
Total Test time (real) = 286.87 sec
```

Each repeated half also had five skips. Both new tests passed on both models.

The first memory-limited ps5 run timed out at 60 s, after reaching the
same bound and check counts as main's earlier 33.492 s overflow answer.
An isolated retry after CTest reported FAILED at 43.014 s. The table uses
that retry and retains the earlier timeout here. The parent also timed out
while investigating this discrepancy. No other recorded SIGKILL occurred
before its configured time limit. These observations reinforce treating
local wall times as guides.


The completed sample gave the following results.

- main — 261 runs, 19 SUCCESSFUL, 27 FAILED, 215 timeouts.
- fix — 261 runs, 25 SUCCESSFUL, 32 FAILED, 204 timeouts.
- parent — 216 runs, 7 SUCCESSFUL, 6 FAILED, 203 timeouts.

Every answer agrees with the YAML expectation. No answer was lost against main.

main and fix, neural-networks — 24 common answers, 463.634 s and 243.520 s.

main and fix, recursified — 22 common answers, 84.003 s and 124.869 s.

main and fix, combined — 46 common answers, 547.637 s and 368.389 s.

parent and fix, neural-networks — 11 common answers, 131.233 s and 184.755 s.

parent and fix, recursified — 0 common answers, 0.000 s and 0.000 s.

parent and fix, combined — 11 common answers, 131.233 s and 184.755 s.

parent and main, neural-networks — 0 common answers, 0.000 s and 0.000 s.

parent and main, recursified — 0 common answers, 0.000 s and 0.000 s.

parent and main, combined — 0 common answers, 0.000 s and 0.000 s.

There are 11 verdict changes from main, all recovered answers. The table includes every measured task, the selected property and wall time in seconds. S means SUCCESSFUL, F means FAILED, T means timeout, and a dash means the parent was outside the requested subset. The parent, main and patched results appear in that order.

| Task | Property | Parent | Main | Patched |
|---|---|---|---|---|
| neural-networks/batchnorm_0_safe.c-amalgamation.i | unreach-call | S 1.66 | T 60.00 | S 2.25 |
| neural-networks/batchnorm_10_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/batchnorm_11_unsafe.c-amalgamation.i | unreach-call | F 24.95 | T 60.00 | F 46.59 |
| neural-networks/batchnorm_1_unsafe.c-amalgamation.i | unreach-call | F 0.76 | T 60.04 | F 2.74 |
| neural-networks/batchnorm_2_safe.c-amalgamation.i | unreach-call | S 5.13 | T 60.01 | S 6.03 |
| neural-networks/batchnorm_3_unsafe.c-amalgamation.i | unreach-call | F 3.24 | T 60.03 | F 7.18 |
| neural-networks/batchnorm_4_safe.c-amalgamation.i | unreach-call | S 3.95 | T 60.01 | S 5.73 |
| neural-networks/batchnorm_5_unsafe.c-amalgamation.i | unreach-call | F 9.80 | T 60.01 | F 8.01 |
| neural-networks/batchnorm_6_safe.c-amalgamation.i | unreach-call | S 20.33 | T 60.00 | S 22.12 |
| neural-networks/batchnorm_7_unsafe.c-amalgamation.i | unreach-call | F 22.02 | T 60.00 | F 37.34 |
| neural-networks/batchnorm_8_safe.c-amalgamation.i | unreach-call | S 4.63 | T 60.00 | S 11.89 |
| neural-networks/batchnorm_9_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/linear_0_safe.c-amalgamation.i | unreach-call | — | S 5.32 | S 0.29 |
| neural-networks/linear_10_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.02 | T 60.00 |
| neural-networks/linear_11_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/linear_1_unsafe.c-amalgamation.i | unreach-call | — | F 10.55 | F 0.43 |
| neural-networks/linear_2_safe.c-amalgamation.i | unreach-call | — | S 13.95 | S 0.99 |
| neural-networks/linear_3_unsafe.c-amalgamation.i | unreach-call | — | F 33.09 | F 1.58 |
| neural-networks/linear_4_safe.c-amalgamation.i | unreach-call | — | S 5.54 | S 0.29 |
| neural-networks/linear_5_unsafe.c-amalgamation.i | unreach-call | — | F 9.22 | F 0.42 |
| neural-networks/linear_6_safe.c-amalgamation.i | unreach-call | — | S 10.12 | S 0.96 |
| neural-networks/linear_7_unsafe.c-amalgamation.i | unreach-call | — | F 27.96 | F 1.05 |
| neural-networks/linear_8_safe.c-amalgamation.i | unreach-call | — | S 12.44 | S 5.91 |
| neural-networks/linear_9_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_1024_thresh_0_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_1024_thresh_1_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_1024_thresh_2_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_1024_thresh_3_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_1024_thresh_4_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_1024_thresh_5_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_128_128_thresh_0_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_128_128_thresh_1_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_128_128_thresh_2_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_128_128_thresh_3_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_128_128_thresh_4_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.01 | T 60.00 |
| neural-networks/poly_128_128_thresh_5_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.01 |
| neural-networks/poly_128_thresh_0_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.01 |
| neural-networks/poly_128_thresh_1_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_128_thresh_2_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.01 | T 60.00 |
| neural-networks/poly_128_thresh_3_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_128_thresh_4_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.01 | T 60.00 |
| neural-networks/poly_128_thresh_5_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_16_16_16_16_thresh_0_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_16_16_16_16_thresh_1_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_16_16_16_16_thresh_2_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_16_16_16_16_thresh_3_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_16_16_16_16_thresh_4_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_16_16_16_16_thresh_5_unsafe.c-amalgamation.i | unreach-call | T 60.01 | T 60.00 | T 60.00 |
| neural-networks/poly_16_16_16_thresh_0_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_16_16_16_thresh_1_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_16_16_16_thresh_2_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.01 |
| neural-networks/poly_16_16_16_thresh_3_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_16_16_16_thresh_4_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_16_16_16_thresh_5_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_16_16_thresh_0_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_16_16_thresh_1_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_16_16_thresh_2_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_16_16_thresh_3_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_16_16_thresh_4_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_16_16_thresh_5_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_256_thresh_0_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_256_thresh_1_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_256_thresh_2_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_256_thresh_3_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.01 | T 60.00 |
| neural-networks/poly_256_thresh_4_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_256_thresh_5_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_32_32_32_32_thresh_0_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_32_32_32_32_thresh_1_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_32_32_32_32_thresh_2_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_32_32_32_32_thresh_3_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_32_32_32_32_thresh_4_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_32_32_32_32_thresh_5_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_32_32_32_thresh_0_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.01 | T 60.00 |
| neural-networks/poly_32_32_32_thresh_1_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_32_32_32_thresh_2_safe.c-amalgamation.i | unreach-call | T 60.01 | T 60.00 | T 60.00 |
| neural-networks/poly_32_32_32_thresh_3_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_32_32_32_thresh_4_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_32_32_32_thresh_5_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_32_32_thresh_0_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_32_32_thresh_1_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_32_32_thresh_2_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_32_32_thresh_3_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_32_32_thresh_4_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.01 | T 60.00 |
| neural-networks/poly_32_32_thresh_5_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_4_4_4_4_thresh_0_safe.c-amalgamation.i | unreach-call | S 34.76 | T 60.00 | S 34.88 |
| neural-networks/poly_4_4_4_4_thresh_1_safe.c-amalgamation.i | unreach-call | — | S 45.15 | S 30.31 |
| neural-networks/poly_4_4_4_4_thresh_2_safe.c-amalgamation.i | unreach-call | — | S 58.50 | S 35.31 |
| neural-networks/poly_4_4_4_4_thresh_3_unsafe.c-amalgamation.i | unreach-call | — | F 36.60 | F 24.00 |
| neural-networks/poly_4_4_4_4_thresh_4_unsafe.c-amalgamation.i | unreach-call | — | F 32.64 | F 24.54 |
| neural-networks/poly_4_4_4_4_thresh_5_unsafe.c-amalgamation.i | unreach-call | — | F 37.17 | F 24.75 |
| neural-networks/poly_512_thresh_0_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_512_thresh_1_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_512_thresh_2_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_512_thresh_3_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_512_thresh_4_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_512_thresh_5_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_64_64_64_thresh_0_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.01 |
| neural-networks/poly_64_64_64_thresh_1_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.01 |
| neural-networks/poly_64_64_64_thresh_2_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_64_64_64_thresh_3_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_64_64_64_thresh_4_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_64_64_64_thresh_5_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_64_64_thresh_0_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_64_64_thresh_1_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_64_64_thresh_2_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_64_64_thresh_3_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_64_64_thresh_4_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_64_64_thresh_5_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_8_8_8_8_thresh_0_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_8_8_8_8_thresh_1_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_8_8_8_8_thresh_2_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_8_8_8_8_thresh_3_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_8_8_8_8_thresh_4_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_8_8_8_8_thresh_5_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_8_8_8_thresh_0_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_8_8_8_thresh_1_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_8_8_8_thresh_2_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_8_8_8_thresh_3_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_8_8_8_thresh_4_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/poly_8_8_8_thresh_5_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/lunarlander_95_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/gcas_7_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/dubinsrejoin_81_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/lunarlander_18_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/softsign_w8_r1_case_0_unsafe.c-amalgamation.i | unreach-call | — | F 1.31 | F 1.05 |
| neural-networks/dubinsrejoin_31_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/cartpole_42_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.01 | T 60.00 |
| neural-networks/lunarlander_55_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/log_4_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/cartpole_75_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/conv1d_6_unsafe.c-amalgamation.i | unreach-call | — | F 6.04 | F 0.88 |
| neural-networks/dubinsrejoin_1_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/prop_bool_v13_c78_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/dubinsrejoin_11_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/prop_bool_v5_c30_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/prop_bool_v144_c432_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.01 |
| neural-networks/lunarlander_14_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/glu_0_safe.c-amalgamation.i | unreach-call | — | S 35.64 | S 25.87 |
| neural-networks/robot_10_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.01 | T 60.00 |
| neural-networks/tanh_5_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/prop_bool_v89_c89_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/lunarlander_86_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/cartpole_33_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.01 | T 60.00 |
| neural-networks/cartpole_70_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/prop_bool_v5_c5_unsafe.c-amalgamation.i | unreach-call | — | F 2.02 | F 0.98 |
| neural-networks/log1p_5_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/prop_bool_v13_c39_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/exp_3_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/lunarlander_51_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/prop_bool_v144_c144_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/tanh_w32_r4_case_0_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/sll_3x20x20x1_case_2_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.01 | T 60.00 |
| neural-networks/softmax_7_unsafe.c-amalgamation.i | unreach-call | — | F 36.45 | F 28.93 |
| neural-networks/dubinsrejoin_88_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/sin_2_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/sll_3x24x24x1_case_5_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/softsign_w4_r2_case_1_unsafe.c-amalgamation.i | unreach-call | — | F 0.53 | F 0.92 |
| neural-networks/lunarlander_76_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/gelu_4_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/softmax_8_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/lunarlander_62_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/dubinsrejoin_33_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/dubinsrejoin_69_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/tanh_w8_r4_case_0_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/prop_bool_v89_c356_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/cartpole_28_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/sll_4x12x12x1_case_5_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/cartpole_91_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/lunarlander_3_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/softmax_11_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/softmax_6_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/dubinsrejoin_21_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/dubinsrejoin_66_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/sll_2x12x12x1_case_2_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/dubinsrejoin_68_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/log_3_unsafe.c-amalgamation.i | unreach-call | — | F 10.30 | F 10.35 |
| neural-networks/prop_bool_v13_c26_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/cartpole_5_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/cos_6_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/glu_2_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/cartpole_60_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/sll_2x20x20x1_case_3_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/sll_3x12x12x1_case_2_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/cartpole_14_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/cartpole_59_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/prop_bool_v55_c110_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/lunarlander_46_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/cartpole_90_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/sll_4x20x20x1_case_5_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/softplus_0_safe.c-amalgamation.i | unreach-call | — | S 10.99 | S 11.88 |
| neural-networks/sll_2x12x12x1_case_0_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/dubinsrejoin_67_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/lunarlander_79_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/prop_bool_v55_c275_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/sll_3x20x20x1_case_3_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/dubinsrejoin_52_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/cartpole_38_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.01 | T 60.00 |
| neural-networks/cartpole_31_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/cartpole_41_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/lunarlander_44_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/cartpole_6_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/tanh_w4_r2_case_1_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/lunarlander_35_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/exp_1_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/cartpole_3_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/sll_2x4x4x1_case_4_safe.c-amalgamation.i | unreach-call | S 55.76 | T 60.01 | T 60.00 |
| neural-networks/expm1_4_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/cartpole_66_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/softmax_9_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/lunarlander_58_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/lunarlander_65_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/sqrt_5_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/gelu_3_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/sll_2x4x4x1_case_2_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/softsign_w8_r3_case_0_safe.c-amalgamation.i | unreach-call | — | S 9.62 | S 9.58 |
| neural-networks/cartpole_45_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/sll_2x20x20x1_case_0_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/sll_4x4x4x1_case_2_unsafe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/sll_4x12x12x1_case_3_safe.c-amalgamation.i | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| neural-networks/avgpool_4_safe.c-amalgamation.i | unreach-call | — | S 12.47 | S 2.26 |
| recursified_nla-digbench/recursified_geo3-ll2.c | no-overflow | F 12.18 | T 60.01 | T 60.00 |
| recursified_nla-digbench/recursified_geo2-ll.c | unreach-call | T 60.01 | T 60.00 | T 60.01 |
| recursified_nla-digbench/recursified_ps6-ll.c | unreach-call | T 60.01 | T 60.00 | T 60.01 |
| recursified_loop-crafted/recursified_simple_array_index_value_1-1.i | unreach-call | — | S 0.16 | S 0.16 |
| recursified_loop-invariants/recursified_eq2.c | unreach-call | — | S 0.15 | S 0.15 |
| recursified_loop-invariants/recursified_odd.c | unreach-call | — | S 0.16 | S 0.15 |
| recursified_nla-digbench/recursified_dijkstra-u.c | unreach-call | T 60.01 | T 60.00 | T 60.00 |
| recursified_loop-invariants/recursified_bin-suffix-5.c | unreach-call | — | S 0.16 | S 0.15 |
| recursified_nla-digbench/recursified_mannadiv.c | unreach-call | T 60.02 | T 60.00 | T 60.01 |
| recursified_nla-digbench/recursified_ps6.c | no-overflow | — | F 20.37 | F 20.72 |
| recursified_nla-digbench/recursified_ps4-ll.c | unreach-call | T 60.00 | T 60.00 | T 60.00 |
| recursified_nla-digbench/recursified_hard-u.c | unreach-call | — | F 0.32 | F 0.79 |
| recursified_loop-crafted/recursified_simple_array_index_value_4.i.v+lhb-reducer.c | unreach-call | T 60.01 | T 60.00 | T 60.01 |
| recursified_nla-digbench/recursified_ps2-ll.c | unreach-call | T 60.01 | T 60.00 | T 60.01 |
| recursified_nla-digbench/recursified_bresenham.c | no-overflow | — | F 0.16 | F 0.63 |
| recursified_nla-digbench/recursified_prod4br.c | no-overflow | — | F 0.19 | F 0.56 |
| recursified_nla-digbench/recursified_ps3.c | no-overflow | — | F 0.31 | F 1.01 |
| recursified_nla-digbench/recursified_geo2.c | no-overflow | — | F 0.16 | F 0.25 |
| recursified_loop-invariants/recursified_even.c | unreach-call | — | S 0.15 | S 0.23 |
| recursified_nla-digbench/recursified_prodbin.c | no-overflow | — | F 0.17 | F 0.44 |
| recursified_loop-simple/recursified_deep-nested.c | unreach-call | T 60.01 | T 60.00 | T 60.01 |
| recursified_nla-digbench/recursified_fermat1.c | no-overflow | — | F 0.41 | F 0.77 |
| recursified_loop-crafted/recursified_simple_array_index_value_2.i | unreach-call | T 60.01 | T 60.00 | T 60.01 |
| recursified_nla-digbench/recursified_geo3-ll.c | unreach-call | T 60.01 | T 60.00 | T 60.01 |
| recursified_nla-digbench/recursified_dijkstra.c | no-overflow | — | F 0.18 | F 0.32 |
| recursified_nla-digbench/recursified_ps5-ll.c | unreach-call | T 60.05 | T 60.00 | T 60.01 |
| recursified_nla-digbench/recursified_fermat2-ll.c | unreach-call | T 60.01 | T 60.00 | T 60.01 |
| recursified_nla-digbench/recursified_divbin2.i | unreach-call | T 60.01 | T 60.00 | T 60.02 |
| recursified_loop-simple/recursified_nested_3.c | unreach-call | — | S 0.15 | S 0.23 |
| recursified_nla-digbench/recursified_cohendiv-ll.c | unreach-call | T 60.01 | T 60.00 | T 60.01 |
| recursified_loop-crafted/recursified_simple_array_index_value_4.i.v+nlh-reducer.c | unreach-call | T 60.01 | T 60.00 | T 60.01 |
| recursified_loop-crafted/recursified_simple_vardep_2.c | unreach-call | — | S 0.15 | S 0.24 |
| recursified_nla-digbench/recursified_knuth.i | unreach-call | T 60.03 | T 60.00 | T 60.01 |
| recursified_nla-digbench/recursified_sqrt1-ll.c | unreach-call | T 60.03 | T 60.00 | T 60.01 |
| recursified_nla-digbench/recursified_sqrt1.c | no-overflow | — | F 3.97 | F 8.59 |
| recursified_nla-digbench/recursified_ps4.c | no-overflow | — | F 9.57 | F 19.92 |
| recursified_loop-invariants/recursified_linear-inequality-inv-a.c | unreach-call | — | S 12.75 | S 24.71 |
| recursified_nla-digbench/recursified_ps5.c | no-overflow | T 60.01 | F 33.49 | F 43.01 |
| recursified_nla-digbench/recursified_geo1-ll2.c | no-overflow | — | F 0.73 | F 1.59 |
| recursified_nla-digbench/recursified_geo1-ll.c | unreach-call | T 60.01 | T 60.00 | T 60.01 |
| recursified_nla-digbench/recursified_cohendiv.c | no-overflow | — | F 0.15 | F 0.24 |

The recovered answers are batchnorm_0_safe.c-amalgamation, batchnorm_11_unsafe.c-amalgamation, batchnorm_1_unsafe.c-amalgamation, batchnorm_2_safe.c-amalgamation, batchnorm_3_unsafe.c-amalgamation, batchnorm_4_safe.c-amalgamation, batchnorm_5_unsafe.c-amalgamation, batchnorm_6_safe.c-amalgamation, batchnorm_7_unsafe.c-amalgamation, batchnorm_8_safe.c-amalgamation, poly_4_4_4_4_thresh_0_safe.c-amalgamation.

Follow-up issues: floating-point base solving for the remaining batchnorm and poly timeouts, overflow base solving for geo3-ll2, the remaining recursified timeouts, and loop retirement after actual inner cuts (#1658).
