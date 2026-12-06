Issue #992's root-fold and prefix-run candidate removes the observed quadratic formula-byte growth on OAT7 and JEN7. The change is in memory.cpp and memory.h; the walker's stored root histories and per-arrival root semantics remain intact.

The initial counters found quadratically many distinct root predicates: 5,669 at OAT7 k=105 and 6,784 at JEN7 k=115. Named roots retain `ite(guard, new, old)` histories. Each exit used to compare those histories with each candidate object. The candidate simplifies only the captured copies with Terms::assuming, using structural positive/negative implication from the exit guard through Terms::entails. Unknown conditions remain, including paths retaining an older pointer. Stack-root pointers use the same fold. Each replacement equals its original under the arrival guard.

The recount passed the gate. E denotes raw entries and R the number of consecutive runs per node/edge key. After folding, root R equals distinct keyed root predicates at every measured prefix. The raw live/edge iteration counts remain quadratic, but their represented runs are linear.

| Task | Bound | Live E/R | Edge E/R | Root E/R after fold |
|---|---:|---:|---:|---:|
| OAT7 | 21 | 276/23 | 841/103 | 61/21 |
| OAT7 | 61 | 2,016/63 | 7,873/363 | 181/61 |
| OAT7 | 105 | 5,778/107 | 24,436/657 | 313/105 |
| JEN7 | 115 | 6,903/117 | 29,688/727 | 343/115 |

Successful trackLeaks calls define one walk-order sequence across all exit sites. LeakGraph keeps its prefix OR, index and entries through existing checkpoint save/restore. An entry keeps closed contributions and an open run. Equal predicates extend only when the last occurrence was the immediately preceding arrival; a changed predicate or a gap starts another run. For disjoint guards, the guards in a..b equal P_b AND NOT P_(a-1). Multiplying by that run's fixed predicate and ORing closed/open contributions exactly reproduces all original guarded entries. A later free cannot overwrite an earlier live contribution. A missing key cannot acquire guards from its gap. Restoring a checkpoint restores the entire prefix/run history, excluding discarded suffix arrivals.

The baseline is #989's merged head 061ddd1e, built separately in build-989 with the same RelWithDebInfo/LLVM 23/Camada/mimalloc settings. Both binaries used identical HEAD model bitcode; hashes are retained. Runs use ILP32, valid-memsafety, incremental step 2, max bounds 105/115, cores 40–43 for OAT7 and 44–47 for JEN7, 6 GiB address space, and at most two owned verifier processes. Dump-only runs have 120-second caps; timed runs have 180-second caps. Each task runs base/candidate/candidate/base back to back on its cores. No benchmark box was used.

| Task | Bound | SMT bytes base/candidate | Reach/rank, each arm |
|---|---:|---:|---:|
| OAT7 | 21 | 98,269/35,784 | 22/22 |
| OAT7 | 61 | 559,300/110,406 | 62/62 |
| OAT7 | 105 | 1,513,336/196,549 | 106/106 |
| JEN7 | 115 | 1,816,471/216,639 | 116/116 |

Summed solve seconds in the two local orders are OAT7 base 52.738/54.496 versus candidate 17.534/17.497, and JEN7 base 67.271/67.632 versus candidate 22.976/22.281. All eight runs completed their final bound with UNKNOWN, exit 2, because loops remain open. These are diagnostic shared-machine measurements, not a general speed claim. Raw walker visits and retained solver history are not made linear by the representation change.

Four new fixtures cover leaks before a later free and conditional named-root reassignment, each with failed/safe variants, ILP32/LP64, and single-bound/incremental runs. All 16 new configurations matched baseline expectations, and the candidate passed all 95 memtrack configurations, including the four existing exit-graph fixtures. The own suite completed in 540.52 seconds with 2,274 passed configurations, four existing skips and zero failures, using the run-local libm worker cap so CTest -j2 stays within two verifier processes. Both suites used cores 40–47; the full-suite cap was 1,800 seconds.

Broader workloads, isolated timing ablations of the two changes, and completed 1,000-iteration uthash verdicts remain untested.
