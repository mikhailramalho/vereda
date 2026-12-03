# Reuse structural condition literals

Recorded 2026-12-03. Related issue: #758.

## Remaining walk cost

The baseline combines #792 and #793 at `6a423449`. These fixes remove the
infeasible table-creation path and stop paths that size queries prove impossible.
They leave substantial growth with the bound: the LP64 SFH test9-2 walk takes
14.526 s at bound 200 and 68.966 s at bound 400.

A CPU profile at bound 200 shows literal-collection work rather than SAT
solving: 22.00% self time inserting into the traversal's visited set, 18.83%
looking up term nodes, 11.92% in `collectLiterals` itself and 9.17% growing or
moving its hash table. Temporary counters record 3.79 million literal-list
requests, 2.77 million misses in the last-condition cache, but only 1,420
distinct condition/polarity pairs. The same guards are repeatedly decomposed
while processing the pointer-heavy program.

## Change and bounds

Keep the last-condition fast path and cache up to 4,096 older lists, keyed by
term identity and polarity. On capacity exhaustion the older lists are cleared.
Each list is still produced by the existing 128-node bounded traversal, in the
same order. Collection depends only on the term structure and polarity; it
does not inspect or retain path facts. The change adds no rewrites, solver
queries or program terms. Terms remain alive throughout the cache's lifetime.

Callbacks still receive a local copy, so nested extraction can replace the last
list or clear the older cache without invalidating the outer iteration. The
unit test covers repeated positive and negative requests and cache eviction
inside a callback. Existing path-fact tests cover sibling-path independence.

## Bounded measurements

Both binaries use LLVM 23.1.6, camada 0.27, Bitwuzla 0.11.1 and RelWithDebInfo.
The input is the unchanged SV-Benchmarks SFH test9-2 fixture documented in the
#758 pointer-load investigation. Runs use the allowed CPU set 20-39,60-79.
These are single samples with other investigation jobs running concurrently,
not measurements of small percentage differences.

| LP64, default checks, explicit bound | Baseline walk | Cached walk | Baseline peak | Cached peak |
| --- | ---: | ---: | ---: | ---: |
| 200 | 14.289 s | 6.426 s | 556 MB | 580 MB |
| 400 | 68.966 s | 37.016 s | 2,033 MB | 2,038 MB |

Both configurations use `--dump-smt-only --dump-dir`. These table entries are
unprofiled; the final bound-200 pair runs alongside one another on cores 22
and 24. The earlier profiled baseline was 14.526 s, and an earlier cached
bound-200 run was 6.180 s. The SMT dumps
are byte-identical at each bound: 118 KiB at 200 and 336 KiB at 400. Check and
symbol counts are unchanged (84/204 at 200, 111/405 at 400). These measurements
cover bounded formula construction, not the full 1,000-insertion verification.

Four additional ILP32 fixtures, at bound 100 with `--property unreach-call`,
also produce byte-identical dumps. BER test9-2 walks in 1.805 to 0.939 s;
FNV test9-2 in 1.772 to 0.907 s. SFH test1-1 stays at 0.019 s and JEN
nondeterministic test1-1 at 0.021 to 0.019 s; these millisecond differences
are neutral.

## Validation

The original ILP32 incremental-BMC unreach-call configuration was also run
with each binary, pinned to core 20, under a 300-second wall limit. Neither
finished verification. The baseline completed bound 227 and the cached build
completed bound 311; their last reported walk statistics were at bounds 229
and 313, respectively, when stopped. The cached
run reached a larger prefix within the same limit; this is progress, not an
end-to-end solution or a same-bound memory comparison.

The Vereda suite has 1,478 passes and one existing skip
(`path_facts_late_branch`), with no failures. The imported sample
(`ctest -LE vereda -I 1,8000,7`) has 443 passes and 491 skips, with no failures.
Both use 40 workers. The six-test `tests/bench.py` watchlist reports no
regressions: 32_floppy wall 87.03 to 86.55 s; github_302 7.32 to 7.24 s;
mem_store_chain_reads 8.53 to 8.64 s; lib_expf_false 5.68 to 5.74 s;
lib_sinf_false 5.48 to 5.50 s; lib_logf_false 2.22 to 2.16 s. Verdicts agree.

The remaining growth at high bounds and completion of the original competition
configuration remain tracked by #758; this cache does not establish a solution
for all 906 uthash tasks.

Follow-up issues: #758.
