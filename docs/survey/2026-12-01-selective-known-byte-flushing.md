# Selective known-byte flushing: reject pending trace evaluation work

Issue #578 has two parts. #582 already landed the formula-preserving per-object array lookup and address construction changes, and the issue comment reports neutral timing for them. The remaining proposal is to flush only older objects when the known-byte cache exceeds 1 MiB. This experiment is based on main 42abe5e9 and is not proposed for merging.

## Prototype

The prototype looks up the lowest object id directly in the Patricia trie, without visiting its bytes, and flushes that object until the cache fits. Object ids approximate allocation order, not last access time. Explicit alias-driven object flushes are unchanged. Removing the now-unused whole-cache flush branch also removes its preliminary scan of every known byte. Every pressure site uses the same helper, including writes and state joins.

The semantic argument is unchanged from individual object flushing: each known byte moves to the same backing data and provenance arrays before its cache entry is erased. Retained objects continue to override their older arrays. Persistent snapshots keep their original byte maps and arrays. This establishes the representation invariant; it does not establish good solver or model-evaluation cost.

The new memory unit test fills the real 1 MiB cache with two objects, stores a pointer, takes a snapshot, and crosses the limit. It fails on main because main also flushes the newer object. The prototype preserves that object, the snapshot, provenance, subsequent writes, and a symbolic read whose values are checked with the solver. The trie test compares the minimum object id with std::map under random writes, erases and snapshots. A new C benchmark, mem_store_two_objects, writes and reads two interleaved arrays across the limit; it is intended to retain performance coverage of the multi-object case.

## Measurements

Build: RelWithDebInfo, LLVM 23.1.6, camada 0.26, shared mimalloc 3.7.0 sources. Builds and tests use cores 0-39. SV-Benchmarks is f3feef51, the exact preprocessed fixtures selected by the YAML tasks, ILP32, incremental BMC and the unreach-call property. Runs use one pinned core, a 120/125 CPU-second soft/hard limit, 6 GiB address space and a 256 MiB output-file limit. The original pair has three rotated base/head repetitions on exclusive cores 4-7; the wider sample below has one completed pair each, so its smaller differences are not treated as established effects.

| Task | Parent wall s | FIFO wall s | Parent walk s | FIFO walk s | Parent peak MiB | FIFO peak MiB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| copysome1-1, medians | 12.05 | 11.87 | 7.81 | 7.69 | 1417 | 1470 |
| copysome1-2, medians | 16.06 | 15.70 | 8.01 | 7.71 | 1590 | 1614 |
| standard_running-1, one pair | 33.67 | 34.74 | 18.85 | 19.44 | 1078 | 1071 |
| mono-crafted_10, one pair | 37.03 | 39.49 | 36.64 | 39.03 | 3899 | 3899 |
| array_ptr_single_elem_init-2, one pair | 27.58 | CPU limit | 24.37 | 19.78 | 1679 | 1345 |

The targeted new C benchmark improved from 10.34 to 7.57 wall seconds (9.77 to 6.94 walking), and peak memory from 1228 to 996 MB in tests/bench.py. The existing store-chain, github_302, lib_expf_false and lib_sinf_false benchmark sample reported no regressions. These positives do not outweigh the timeout below.

A 99 Hz software CPU profile of parent copysome1-1 has roughly 1,000 samples; the known-byte range walk inside flushObject accounts for 3.37% self time over the complete execution. This is self time, not inclusive walk cost. Recording required disabling build-id collection/cache writes; reporting without call-graph processing succeeded, while the detailed call-graph report stalled and was stopped.

The retained prototype passed all 1,257 Vereda tests in 61.07 seconds. The imported sample registered 164 tests with no failures (7.55 seconds). These passing suites did not expose the counterexample timeout in the wider SV-Benchmarks sample.

## Blocking regression and rejected refinements

array_ptr_single_elem_init-2 reaches its counterexample sooner, but stops progressing near trace state 436907 / iteration 87380 and exceeds 120 CPU seconds. The parent completes the entire counterexample in about 28 seconds. A five-second profile during the stall puts time in Bitwuzla array-model construction/canonicalization, node allocation and map operations. A symbolized debugger stack confirms Model::reaches -> Model::value -> getBool -> Bitwuzla ArraySolver::construct_model_value/canonicalize_array_value.

Preserving the object currently being written instead of evicting it did not remove the stall. Neither did experimental model-reader changes that selected direct ITE arms using cached guards, decided Boolean connectives from cached model values, or supplied singleton ranges from cached integer values. Those extra changes were discarded. Their patches and raw artifacts remain under /tmp/claude-1000/agent-578/work/measure; the branch retains only the original FIFO prototype and its tests so that the regression can be reproduced.

Do not merge this prototype or close #578 on the basis of faster walking. The full counterexample/witness path must be measured. The next step is #666, then remeasurement of selective eviction against the unchanged full-flush policy, including time and memory regressions. No PR is opened for this experiment.

Follow-up issues: #666 tracks whole-array model construction while evaluating counterexample guards. #578 remains open.
