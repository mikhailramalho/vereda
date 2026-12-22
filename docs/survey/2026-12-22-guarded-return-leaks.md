# Prove callee-return leak graphs under their path guard

Under valid-memsafety every return from a function other than the entry one
checks that each live heap object is still reachable. The walker built that
claim with `Memory::untracked(st, roots, stackRoots)`, which ran `trackLeaks`
under the guard `true`. `trackLeaks` simplifies the graph's roots and edges
under its guard, and since #2425 first tries to prove that definite roots and
definite edges reach every reportable object. With `true` neither works: an
allocation's existence (`malloc_succeeds#i`) and every pointer read through a
path-dependent value stay undecided. Each return then got a fresh fixpoint
with one `reach#` and one `rank#` per heap object, so a loop that calls a
function once per list node built a graph quadratic in the list length and
the solver re-proved it at every bound.

The claim is `guard and lost`, so `lost` matters only where the guard holds.
The single-shot query now passes the return's guard to `trackLeaks`, as
deferred exits and induction goals already do. Simplifying a term under the
facts its guard entails, and dropping a graph that the guard proves rooted,
keep `guard and lost` unchanged. Where the proof fails, the graph is the
same exact (ranked) encoding as before, with the guard conjoined to each
predicate and edges simplified under it. Unwinding, induction and deferred
exits are untouched, and valid-memcleanup does not build graphs.

## Measurements

Instruction counts are `perf stat -e instructions:u`, three runs, the binary
on saved IR with the wrapper's valid-memsafety schedule (`--unlimited-k-steps
--k-step 2`). Base is main at 5322a1ac1.

| Workload | Base instr. | Head instr. | Base | Head |
|---|---:|---:|---|---|
| 100-node list walked through a callee | 61.17e9 | 0.156e9 | TRUE 20.6 s, 380 MB | TRUE 0.26 s, 49 MB |
| same with 200 nodes | | | timeout (100 s) | TRUE 1.7 s |
| uthash BER test7-1 (exits only) | 14.378e9 | 14.380e9 | TRUE | TRUE |
| ldv-memsafety memleaks_test18_2 | 12.32e9 | 18.33e9 | FALSE | FALSE |
| memsafety test-0220 | 79.01e9 | 82.61e9 | FALSE | FALSE |
| 32_floppy.c.ll (default checks) | 235.167e9 | 235.173e9 | FALSE | FALSE |
| 27_exStbFb.c.ll (default checks) | 2.9998e9 | 2.9961e9 | FALSE | FALSE |

The two perf-tracker files do not check leaks, so the change cannot reach
them; the difference is noise. memleaks_test18_2 and test-0220 are
satisfiable leak claims. Their guarded formula is smaller (memleaks_test18_2
at k7: 292 instead of 316 definitions, 53 instead of 54 `reach#`), but the
solver took 1.4 s instead of 0.12 s to find the model of the return claim at
line 779. With the guard used only for simplification and not in the graph
predicates it took 0.35 s, so this is search variance on one satisfiable
query rather than a larger encoding.

With the wrapper at 60 s:

- uthash test9-2 under valid-memsafety, all six hashes (BER, FNV, JEN, OAT,
  SAX, SFH): timeout at k1001 on main, TRUE in 10.4 to 13.6 s. The lookup
  loop calls `test_int_int` 500 times; every return built a 1,000-object
  graph, now proved rooted.
- The 148 valid-memsafety tasks main already solved: same verdict on all;
  ldv-validator s3c-hwmon (expected false, valid-deref) went from timeout to
  FALSE_DEREF in 19.1 s. Summed wall time 366 s to 318 s. Only
  memleaks_test18_2 (3.7 to 5.1 s) slowed by more than a second.
- A 30-task random sample of the unresolved non-uthash valid-memsafety tasks
  (lists, busybox, HACL, ldv): no change; all 28 single-file tasks time out
  both ways (the two multi-file HACL tasks were not run).

Removing a callee-return claim can lengthen the walk of a bound: only open
claims stop the walker from unrolling folded loops past the bound, so a
program whose returns no longer leave claims runs further at each bound.
On HACL Bignum256_32 dynamic (valid-memsafety, expected true) the k1 walk
went from 22 objects and 98 checks in 0.1 s to 336 objects and 39 checks in
5.1 s, and the 60 s run stopped at k7 instead of k15; it times out both
ways. Three HACL memtrack tasks (expected false) also time out both ways,
at k7/k1/k7 instead of k15/k7/k7.

## Tests

`memtrack_return_chain_safe.c` and `memtrack_return_chain_false.c` walk a
five-node list through a callee, the false twin after unlinking the second
node; `--multi-property` requires the callee's return to report it. Natively
with `-fsanitize=address,undefined` (at -O1; at -O0 a stale stack slot hides
the node) LeakSanitizer reports 16 bytes for the false twin and nothing for
the safe one. `memtrack_return_chain_smt.c` checks that the safe twin's
formula has no `reach#`; main's has them. `memtrack_incremental_return_smt.c`
expected `rank#` from callee returns whose graph the guard now proves rooted;
it now uses a return after a nondeterministic unlink, whose graph stays
undecided and still needs the exact ranked encoding.

## Other candidates

- `src/memory/memory.cpp`, `Memory::trackLeaks`: `pointers(st, ...)` and
  the root-slot scan run before the #2425 proof, so a proved exit still pays
  a scan of every object; a loop of n allocation exits costs O(n^2) walk
  work. Expected gain: walk time on allocation-heavy exits (unmeasured).
  Exact if the proof used only the definite edges it
  reads, but those come from the same scan, so the gain needs an
  incremental edge index, not a skip.
- uthash `*_nondet_test2/3/4` stay at k3: 224 checks over symbolic hashes,
  solver-bound, not a memory-model cost.

Follow-up issues: none
