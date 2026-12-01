# Selective byte-cache eviction after the read-over-write fix

This entry supersedes the rejection in 2026-12-01-selective-known-byte-flushing.md. PR #669 fixes the exact counterexample-guard query that blocked #578, so the selective eviction prototype was merged with that prerequisite and current main and measured again. The prerequisite remains a separate change; it is included in both timing configurations.

## Final policy

Once more than 1 MiB of byte values are cached, flush the object with the lowest allocation id and repeat only until the cache fits. The Patricia trie finds that id without visiting any of the object's byte-level nodes. This is allocation order, not an LRU policy, and needs no timestamps or per-state queue. All five cache-pressure sites share the helper, including state joins. Alias-driven object flushes are unchanged.

The data/provenance representation invariant is unchanged: flushObject transfers every cached byte of the evicted object to its backing arrays before eraseObject removes its cache entries. Other objects retain their cached overrides. Both the known-byte and separate-array maps are persistent, so earlier states remain intact. The unit test covers retained newer bytes, a snapshot, pointer provenance, later overwrites and a solver-checked symbolic read. The new two-object C regression exercises cache pressure in performance CI using the head fixture for the baseline too. The obsolete whole-cache flush implementation and its scan of every byte are removed.

## Baseline and measurements

Baseline is main de899f18 plus #669 (7da2b4ed), locally merged as 2d243bfc. The candidate contains the same changes plus selective flushing. LLVM 23.1.6, camada 0.26, mimalloc 3.7.0 and RelWithDebInfo match between builds. SV-Benchmarks is f3feef51; each fixture comes from its YAML, ILP32, incremental BMC and unreach-call. Runs use exclusive core pairs 4/5 and 6/7, swap base/head core assignments between repetitions, and include complete counterexample printing. Each has 120/125 CPU-second limits, 6 GiB address space and a 256 MiB per-output-file limit. All builds and tests use cores 0-39.

Three-run medians:

| Task | Base CPU s | Selective CPU s | Base wall s | Selective wall s | Base peak MiB | Selective peak MiB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| copysome1-1 | 21.39 | 20.23 | 22.02 | 21.85 | 1416 | 1470 |
| copysome1-2 | 28.38 | 27.44 | 29.40 | 28.48 | 1591 | 1613 |
| array_ptr_single_elem_init-2 | 27.14 | 23.19 | 27.74 | 24.64 | 1679 | 1345 |
| standard_running-1 | 32.93 | 32.35 | 34.99 | 34.10 | 1075 | 1078 |
| mono-crafted_10 | 36.74 | 37.44 | 38.00 | 38.86 | 3899 | 3899 |

The formerly blocked task now completes in every run, improves about 15% in CPU time and uses about 20% less peak memory. Its six counterexample sections (both builds, three repetitions) are byte-for-byte identical: 95,734,234 bytes, SHA-256 79c29bb56516e71d42f69e1f8cc29d6f36e23be6bf5b2be7e3d054e915a02087. All sampled verdicts agree.

The copysome gains are modest and their retained-cache memory cost is real: about 54 and 23 MiB respectively. mono-crafted_10 is about 2% slower in CPU time; standard_running is roughly neutral. Allocation-order eviction is not claimed to improve every workload. CPU and wall medians are reported independently, and timing variation means small differences should not be overinterpreted.

The regression performance runner reported no regressions across six cases. mem_store_two_objects improved from 9.77 to 7.45 wall seconds, walk 9.37 to 7.12 seconds, peak 1228 to 996 MB. Controls were store-chain 9.51 to 9.34 wall seconds, github_302 9.55 to 9.17, lib_expf_false 6.95 to 6.85, lib_sinf_false 6.31 to 6.38, and 32_floppy 174.04 to 172.78 (peak 1690 to 1680 MB). The two-object result is a single runner comparison, not a three-run median. No full ReachSafety sweep was run.

## Validation and remaining work

All 1,302 Vereda tests passed with -j8 (101.56 seconds). The imported sample registered 164 tests: 79 passed, 85 skipped, no failures (10.27 seconds). The new cache-pressure and minimum-object tests pass on the merged branch. A -j16 suite run hit the test_configurations fixture's artificial 0.5-second timeout; its isolated retry passed unchanged, as did the full -j8 run. #670 records that independent test-harness flake; this PR does not change it.

Raw logs, immutable binaries and scripts are under /tmp/claude-1000/agent-578/work/measure/resumed, with the baseline worktree at /tmp/claude-1000/agent-578/base. The PR depends on #669 and should merge only after that prerequisite. The earlier conditional-current-object and model-reader experiments remain rejected and are not included.

Follow-up issues: #666 is addressed by prerequisite PR #669; #668 tracks the wider byte-backed read fold; #670 tracks the mock-timeout flake. The remaining selective-eviction part of #578 is implemented here.
