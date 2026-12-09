# Eager heap-state joins in allocation loops (#1219)

Investigation only, on main at 95d7e6a2; no code change was kept. Timings come from the loaded main machine and show growth only.

The probe from #1219 repeatedly mallocs an int, exits on failure, stores/reads 1, and frees. Temporary counters locate the quadratic walk work in memory-state joins after the loop body has unrolled, rather than in the address-reuse scan at allocation. That scan is disabled here: no integer address comparisons enable `reuseFreed`.

| Bound | Terms before last allocation | Terms after walk | Byte differences processed by joins | SMT dump bytes |
|---:|---:|---:|---:|---:|
| 100 | 8,119 | 62,261 | 40,400 | 132,107 |
| 200 | 12,419 | 230,111 | 160,800 | 266,972 |
| 400 | 21,019 | 895,811 | 641,600 | 539,572 |
| 800 | 38,219 | 3,547,211 | 2,563,200 | 1,084,775 |

These byte-difference totals are exactly `4*N*(N+1)` for the measured bounds. The quadratic node total includes intermediate terms that never reach the final solver query. Dump bytes include progress output; final dumps have N-1 syntactic select/store occurrences each. Two aggregate lifetime-check records remain, and ordinary runs create 2N symbols.

`walker::merged` collects snapshots from loop exits. `Memory::merge` falls back to pairwise `Memory::ite` when backing arrays differ. `ite` diffs the known-byte maps, materializes missing cells with `readByte`, and constructs per-byte data/provenance choices. Earlier heap objects remain in these maps after free. Joining against paths on which an object did not exist still builds choices against its pre-allocation array contents. Clang also emits a shared cleanup PHI/switch for the early return, creating joins before the walker redispatches failure and success.

A dump-only N=400 perf sample attributed 27.24% self samples to `Terms::assumed`, 12.31% to term-node lookup and 10.03% to simplification-memo insertion. `Terms::ite` invokes `given`/`assuming` on bit-vector arms, repeatedly simplifying the byte choices produced by joins.

There is a separate lifetime-array cost: `Memory::freed` selects from `st.dead` at the nullable pointer object ID. `free` stores true at that ID and joins retain array ITE histories. Those reads do not cheaply reduce to false for fresh objects. Concrete reads also stop folding beyond the 256-step `Terms::read` budget. The SMT text remains linear, but native array reasoning over the history is expensive. This attribution uses expression inspection and ablation; internal solver clause growth was not measured.

Loaded-box measurements, seconds (use growth only):

| Variant | 100 walk/solve | 200 walk/solve | 400 walk/solve |
|---|---:|---:|---:|
| Original | 0.479 / 1.013 | 1.702 / 5.000 | 7.022 / 30.196 |
| Remove free | 0.214 / 0.000 | 0.841 / 0.000 | 3.403 / 0.000 |
| Replace early return with assume(p != 0) | 0.092 / 0.959 | 0.286 / 5.605 | 1.298 / 53.039 |
| Force malloc success | 0.050 / 0.000 | 0.188 / 0.000 | 0.934 / 6.599 |

The original N=800 run completed in 31.868/158.478 seconds with 2,353 MB peak memory. Removing free eliminates remaining checks but leaves quadratic walking. Removing the early return reduces walking without fixing solving. Forced success does not remove quadratic walking either; at N=800 it took 4.470/6.461 seconds, and lifetime checks reappear past the fold budget. All these verdicts were successful.

The existing eager byte-cache join must process its quadratic set of differing cells. A linear implementation needs a change to retention or materialization: object-existence-aware joins, deferred per-object choices, or a policy for retiring unreachable/dead contents. Such a policy must cover aliases, optional pointer checking, leak properties, rollback, snapshots, initialization/provenance and stack lifetime restart. It also needs a complementary exact lifetime summary for fresh IDs. This crosses the requested memory-model redesign boundary, so implementation work stopped. This is a diagnosis of the current representation, not a proof that no localized optimization could ever help. No larger fold budget, unsafe discard of freed contents, or forced-success semantic shortcut was retained. General cleanup jump threading is a separate possible optimization and would not by itself address all ablations.

Validation: full Vereda suite: 3,592 registered, 3,587 passed, 5 skipped, zero failures; imported malloc/free/heap/dynamic selection: 187 registered, 101 passed, 86 skipped, zero failures. Three diagnostic probes ran natively with clang ASan/UBSan and an eight-iteration deterministic nondet harness: all exited 0 without diagnostics, matching bounded successful verdicts. Leak detection was disabled because the no-free variant deliberately leaks and leak checking was not requested. No new regression C programs were added; existing tests retain their configured bitness.


Deferred candidates: object-existence-aware/deferred joins; exact fresh-object lifetime summaries; separate evaluation of cleanup-path threading with witness/leak coverage.

Follow-up issues: #1221 (object-aware or deferred joins), #1222 (lifetime checks on fresh objects).
