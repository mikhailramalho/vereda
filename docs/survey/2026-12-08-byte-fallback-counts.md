Byte fallback survey, 2026-12-08; measurements continued on December 9. Temporary counters were removed; verifier behavior was not changed. Measured Vereda `101b64e19b1b` and sv-benchmarks `7512b3bc7703`. Scripts, manifests, per-run logs, snapshots and full results are under `scratch/`. Counters were temporary in `src/memory/memory.cpp`. The runner appended one `[INFO] Byte fallbacks:` line from each shared-memory snapshot because the driver uses `_Exit`; snapshots also survive killed runs. `scratch/instrumentation.patch` preserves the instrumentation for review.

Seed `20261208` selected 150 unreach-call and 100 valid-memsafety YAML entries with Boolean expected verdicts from raw pools of 24,260 and 20,427. One witness-validation entry was rejected and replaced by a seeded draw from remaining verification entries. All loop-acceleration and array-examples tasks and both IR trackers brought the total to 394 property runs on 390 distinct YAML/IR tasks. The two def-behavior-only directory tasks used unreach-call because the front end does not support def-behavior. IR inputs were read from `/home/mgadelha/tools/vereda/tests/`; `scratch/ir-sha256.txt` records their hashes. Measurement launches used CPUs 0–19 and at most four verifiers, each under `gnutimeout -s KILL 120`. C inputs used `vereda.py`, LLVM 23 clang, YAML data models and `--property-file`; unreach-call used `--k-induction`.

A/B/C/E use property-file runs. ReachSafety runs also received `--ub-uninit-check`, which is gated off for unreach-call. MemSafety runs were repeated without that flag because it disables their static proof shortcut; prior flagged logs are retained separately. D uses a separate 394-run `--property all --ub-uninit-check` pass because selected properties disable init tracking. Companion verdicts are not SV-COMP results. Property-pass outcomes: 121 exit -9, 170 exit 0, 98 exit 1, 5 exit 2. Uninit-pass outcomes: 175 exit -9, 105 exit 0, 109 exit 1, 5 exit 2.

Calls count fallback entries; bytes count destination byte slots admitted at entry, including the full bound for symbolic lengths, not runtime length or unique addresses. A killed call may not finish its admitted span; later calls are unobserved. Refusals that throw before byte expansion are excluded. A is symbolic set/copy rejected for destination elements after trying writeRange. B is any byte fallback involving a field-partitioned destination, or copy source. C is guarded symbolic expansion below 1,024 bytes or constant partial havoc below it. D is per-byte writeInitRange/copyInitBytes up to 1,048,576 bytes. E counts constant set/copy fast-path misses, including small whole-object misses. Categories overlap.

Each table totals calls and bytes across property runs and counts distinct tasks hit. The ten largest tasks follow, or all hitters when fewer than ten; rows stack two tasks in the same order in every column. Walk/solve seconds sum existing base and inductive-step log lines across that task’s runs; repeated cumulative solve lines within one phase use the last value. `+` marks incomplete logged time; n/a means no time line. These are instrumented-run times, not speedup measurements.

A. Symbolic element fallback (#1153).

| Task | Calls | Expanded bytes | Walk s | Solve s |
|---|---:|---:|---:|---:|
| Total: 0 tasks, 0 hit runs | 0 | 0 | — | — |

B. Field fallback (#1161).

| Task | Calls | Expanded bytes | Walk s | Solve s |
|---|---:|---:|---:|---:|
| Total: 1 tasks, 1 hit runs | 1 | 800 | — | — |
| `Juliet_Test/CWE121_Stack_Based_Buffer_Overflow---s05---CWE121_Stack_Based_Buffer_Overflow__CWE805_struct_alloca_memmove_51_good` | 1 | 800 | 0.004 | 0.004 |

C. Small-range fallback (#1162).

| Task | Calls | Expanded bytes | Walk s | Solve s |
|---|---:|---:|---:|---:|
| Total: 8 tasks, 8 hit runs | 28 | 567 | — | — |
| `coreutils-v9.5-units/relpath_relpath_identical_paths_functional`<br>`Juliet_Test/CWE122_Heap_Based_Buffer_Overflow---s06---CWE122_Heap_Based_Buffer_Overflow__c_CWE129_connect_socket_21_good` | 1<br>11 | 197<br>154 | 0.484+<br>0.237 | 14.065+<br>6.017 |
| `Juliet_Test/CWE122_Heap_Based_Buffer_Overflow---s06---CWE122_Heap_Based_Buffer_Overflow__c_CWE129_connect_socket_65_bad`<br>`Juliet_Test/CWE122_Heap_Based_Buffer_Overflow---s06---CWE122_Heap_Based_Buffer_Overflow__c_CWE129_connect_socket_64_good` | 6<br>3 | 84<br>42 | 0.060<br>0.096 | 0.464<br>1.163 |
| `ldv-linux-3.14/linux-3.14_linux-usb-dev_drivers-net-wireless-airo.cil`<br>`Juliet_Test/CWE121_Stack_Based_Buffer_Overflow---s01---CWE121_Stack_Based_Buffer_Overflow__CWE129_listen_socket_53_bad` | 2<br>2 | 32<br>28 | n/a<br>0.014 | n/a<br>0.050 |
| `tests/esbmc-unix2/27_exStbFb.c.ll`<br>`Juliet_Test/CWE127_Buffer_Underread---s01---CWE127_Buffer_Underread__CWE839_connect_socket_12_bad` | 2<br>1 | 16<br>14 | 8.958+<br>0.006 | 31.791+<br>0.009 |

D. Init-flag fallback (#1163; companion pass).

| Task | Calls | Expanded bytes | Walk s | Solve s |
|---|---:|---:|---:|---:|
| Total: 70 tasks, 70 hit runs | 1,943 | 159,127 | — | — |
| `intel-tdx-module/tdh_sys_update__expected__cover_exit_havoc_memory`<br>`Juliet_Test/CWE127_Buffer_Underread---s01---CWE127_Buffer_Underread__char_alloca_cpy_06_good` | 8<br>106 | 53,642<br>15,694 | 1.417<br>0.052 | 2.570<br>0.200 |
| `cir2c-esbmc/cir2c-esbmc_deque_deque_assign`<br>`Juliet_Test/CWE124_Buffer_Underwrite---s01---CWE124_Buffer_Underwrite__char_declare_cpy_06_bad` | 748<br>103 | 12,252<br>10,197 | 0.066<br>0.051 | 0.000<br>0.202 |
| `Juliet_Test/CWE124_Buffer_Underwrite---s01---CWE124_Buffer_Underwrite__char_declare_cpy_64_good`<br>`neural-networks/tanh_w32_r3_case_0_safe.c-amalgamation` | 103<br>13 | 10,197<br>9,060 | 0.051<br>0.263+ | 0.263<br>0.517+ |
| `Juliet_Test/CWE122_Heap_Based_Buffer_Overflow---s10---CWE122_Heap_Based_Buffer_Overflow__c_dest_char_cpy_04_bad`<br>`Juliet_Test/CWE122_Heap_Based_Buffer_Overflow---s10---CWE122_Heap_Based_Buffer_Overflow__c_dest_char_cpy_15_bad` | 52<br>52 | 5,148<br>5,148 | 0.052<br>0.052 | 0.203<br>0.202 |
| `Juliet_Test/CWE122_Heap_Based_Buffer_Overflow---s10---CWE122_Heap_Based_Buffer_Overflow__c_src_char_cpy_41_bad`<br>`Juliet_Test/CWE121_Stack_Based_Buffer_Overflow---s08---CWE121_Stack_Based_Buffer_Overflow__dest_char_declare_cat_45_good` | 52<br>50 | 5,148<br>4,950 | 0.142<br>0.050 | 3.714<br>0.245 |

E. Constant set/copy fallback.

| Task | Calls | Expanded bytes | Walk s | Solve s |
|---|---:|---:|---:|---:|
| Total: 97 tasks, 97 hit runs | 1,581 | 136,014 | — | — |
| `ldv-linux-4.0-rc1-mav/linux-4.0-rc1---drivers--scsi--be2iscsi--be2iscsi.ko.cil`<br>`Juliet_Test/CWE127_Buffer_Underread---s01---CWE127_Buffer_Underread__char_alloca_cpy_06_good` | 12<br>106 | 20,000<br>15,694 | n/a<br>0.101 | n/a<br>0.201 |
| `regression/drivers--net--phy--spi_ks8995.ko_000.a8e510f.08_1a.cil`<br>`Juliet_Test/CWE124_Buffer_Underwrite---s01---CWE124_Buffer_Underwrite__char_declare_cpy_06_bad` | 140<br>103 | 14,560<br>10,197 | 93.470+<br>0.097 | 0.489+<br>0.203 |
| `ldv-linux-3.4-simple/43_1a_cilled_ok_nondet_linux-43_1a-drivers--misc--apds9802als.ko-ldv_main0_sequence_infinite_withcheck_stateful.cil.out`<br>`Juliet_Test/CWE122_Heap_Based_Buffer_Overflow---s10---CWE122_Heap_Based_Buffer_Overflow__c_src_char_cpy_41_bad` | 54<br>103 | 9,072<br>7,698 | 66.927+<br>0.104 | 50.837+<br>0.204 |
| `Juliet_Test/CWE122_Heap_Based_Buffer_Overflow---s10---CWE122_Heap_Based_Buffer_Overflow__c_dest_char_cpy_04_bad`<br>`Juliet_Test/CWE122_Heap_Based_Buffer_Overflow---s10---CWE122_Heap_Based_Buffer_Overflow__c_dest_char_cpy_15_bad` | 51<br>51 | 5,049<br>5,049 | 0.063<br>0.064 | 0.204<br>0.207 |
| `Juliet_Test/CWE121_Stack_Based_Buffer_Overflow---s08---CWE121_Stack_Based_Buffer_Overflow__dest_char_declare_cat_45_good`<br>`Juliet_Test/CWE121_Stack_Based_Buffer_Overflow---s08---CWE121_Stack_Based_Buffer_Overflow__src_char_alloca_cat_03_bad` | 50<br>52 | 4,950<br>3,874 | 0.055<br>0.026 | 0.247<br>0.105 |

Recommended order: #1163, #1162, #1161, #1153. #1163 applies when uninit checks are enabled. C hit 8 tasks, B 1, and A 0. E hit 97 tasks and needs its own follow-up for default property runs. This orders measured expansion volume and frequency; it predicts no solve-time reduction.

Checks after counter removal: vereda: 3462 passed, 5 skipped, 0 failed / 3467; kinduction: 189 passed, 27 skipped, 0 failed / 216. Both requested ctest commands used -j16 with four-verifier scheduling and the existing 300 s regression limit. No new proof path or C regression example was added. Native sanitizer checks and new false-proof tests therefore do not apply.

Follow-up issues: #1153 covers symbolic element writes, #1161 covers field partitions,
#1162 covers small ranges, #1163 covers init flags, and #1183 covers constant partial
copy/set fallbacks (E). Larger or unbounded refusals and workloads outside this
sample remain unmeasured.
