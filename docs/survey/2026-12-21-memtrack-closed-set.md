# A closed set suffices for a positive memtrack query

At 85f2a2aba, Memory::untracked in src/memory/memory.cpp (2231–2285)
uses the [reachability encoding](2026-12-03-memtrack-reachability.md).
For every heap object incident to an edge it creates one Boolean and
one rank, then constrains reachability in both directions. The lower
rank of a predecessor certifies a finite path from a root. This prevents
a rootless cycle from explaining its own reachability. Even the
[shared exit graph](2026-12-06-memtrack-exit-graph.md) repeats that
cost as bounds advance. The [return-check experiments](2026-12-06-memtrack-return-check-cost.md)
considered acyclic substitution and bounded propagation.

## Diagnostic

Keep the Boolean for each incident object and the implication from
root membership or a live incoming edge from an included object.
Delete the rank variables, lower-rank comparisons and reverse implication.
Keep every edge, guard, root and liveness test. Keep the final disjunction
over live, reportable objects outside the selected set. Isolated objects
continue to use their root predicate directly.

Fix the program inputs, guards and memory. Every such closed set contains
all reachable objects by induction on path length. Omitting a live
reportable object therefore certifies a real leak. Conversely, if a leak
exists, the actual reachable set witnesses the query. A rootless cycle
can be omitted as a whole. A cycle with a root must be included in full
along its live edges.

This proves equivalence for an existential positive violation query.
It does not make an arbitrary model of the Booleans the exact reachable
set. Code that reads individual flags as a reachability answer, negates
a formula under the same free auxiliaries, or shares choices across
independent graphs would need separate justification. The current
walker uses the formula positively for thread completion (2921),
deferred exits (3821), and immediate and induction goals (14967, 15010).
It skips leak assumptions on induction back edges (14960). Keep the
fresh symbols local to each graph and retain the existing guard handling.

A separate exhaustive check on three vertices compared reachability
by three rounds of propagation with existence of a closed set excluding
a live reportable vertex. All 262,144 combinations of the nine directed
edge bits and three masks (roots, live objects and reporting exemptions)
agreed.

## Measurements

Build both variants from 85f2a2aba in RelWithDebInfo with LLVM 23.1.6,
camada 0.27, Bitwuzla 0.11.1 and mimalloc 3.7.0. In the diagnostic
delete lines 2263, 2264, 2268, 2275 and 2278 in memory.cpp and remove
the lower initializer from line 2271. No other production code differs.
Run each binary through the same frontend with the SV-Benchmarks
checkout at eb5dbd4c217.

```sh
taskset -c 10 perf stat -e instructions:u -- timeout -k 2 50 \
  ./vereda.py --bin "$binary" --clang "$clang" -m32 \
  --property-file "$sv/c/properties/valid-memsafety.prp" \
  "$sv/c/uthash-2.0.2/uthash_OAT_test7-1.i" --unwind 105
```

For the OAT run above, adding `--dump-smt-only --dump-dir DIR`
cuts formula.smt2 from 251,227 to 196,047 bytes. The 106 reach
Booleans remain. All 106 seven-bit rank variables disappear.

[Raw measurements](2026-12-21-memtrack-closed-set.csv) use base
for main and cut for the diagnostic. Each trial runs both binaries,
reversing order on odd trials. Wall time includes the frontend,
timeout wrapper and perf. Walk, solve, total and peak MB are self
reported by Vereda. Instructions count user mode for the whole command.
The host was shared. CPU 10 ran each main comparison serially, CPU 11
ran the separate LDV controls. Pilot runs overlapped tests on other
CPUs. Bound 0 in the CSV means no explicit unwind option.

### Incremental and fixed bounds

For JEN substitute uthash_JEN_test7-1.i. For the incremental series
replace the unwind option with `--incremental-bmc --max-k-step 61 --k-step 2`
and sum the per-bound walk and solve times for 31 odd bounds. Each row
shows independent medians from main → diagnostic. The inc series uses
two mirrored pairs on CPU 11 and the final fixed-bound series uses four
pairs on CPU 10. Times are seconds. Instructions are in billions.

| Input | Walk | Solve | Total | Wall | Peak MB | Instructions |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Incremental OAT 61 | 0.245 → 0.215 | 12.716 → 5.963 | 13.005 → 6.234 | 13.302 → 6.548 | 221 → 100 | 20.974 → 10.401 |
| Incremental JEN 61 | 0.259 → 0.193 | 10.878 → 5.255 | 11.195 → 5.504 | 11.549 → 5.842 | 179.5 → 106 | 16.636 → 10.458 |
| Fixed OAT 61 | 0.104 → 0.096 | 0.409 → 0.276 | 0.556 → 0.409 | 0.886 → 0.736 | 63 → 63.5 | 1.430 → 1.148 |
| Fixed JEN 61 | 0.101 → 0.098 | 0.428 → 0.368 | 0.585 → 0.522 | 0.936 → 0.837 | 63.5 → 64 | 1.496 → 1.341 |
| Fixed OAT 105 | 0.192 → 0.188 | 0.696 → 1.008 | 0.934 → 1.238 | 1.238 → 1.538 | 86 → 88.5 | 2.277 → 2.831 |
| Fixed JEN 115 | 0.225 → 0.221 | 0.712 → 0.738 | 0.990 → 1.013 | 1.337 → 1.337 | 90 → 84 | 2.422 → 2.381 |

All these cases reached the chosen bound with UNKNOWN. The two
incremental wall times roughly halved, and the solver did most of
the work. OAT 105 slowed down in every fixed-bound pair despite the
smaller SMT file. Its instruction count rose 24%.

The deeper series repeats the incremental command once per binary
with a maximum bound of 85. OAT fell from 20.957 to 10.749 seconds
wall, JEN from 19.658 to 10.448. Peak memory fell from 224 and 232 MB
to 124 MB each. All four returned UNKNOWN at the cap.

### Other controls and priorities

Two mirrored pairs on ldv-memsafety/memleaks_test13.i (ldv) gave TRUE.
Both _1 and _2 variants gave FALSE_MEMTRACK each time. All changed
less than 0.2% in median instruction count. The held and lost controls
in tests/vereda (memtrack_cycle_held.c and memtrack_cycle_false.c) kept
TRUE and FALSE_MEMTRACK respectively. The diagnostic passed all 204
tests selected by `ctest --test-dir build -R "^vereda/.*memtrack" -j8`.

Single pilot pairs on memsafety-ext showed little general benefit on
those inputs. dll_extends_pointer.i (dll, bound 6) took 4.839 and 4.840
seconds wall with UNKNOWN. Both skiplist_3lvl.i (skip, bound 3) and
tree_cnstr.i (tree, bound 4) hit the 50-second limit on both binaries.
The CSV omits unavailable final totals, solve times and peak memory
on timeouts.

Prioritize testing the closed-set query with incremental memtrack on a
wider range of workloads, including completed deep proofs and refutations.
Keep the existing encoding as the comparison for single queries. The
fixed-bound regression and the limited range of incremental examples
make a universal change premature. No production code changed.

Follow-up issues: none
