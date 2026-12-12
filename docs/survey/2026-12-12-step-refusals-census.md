# First k-induction refusals on 120 expected-TRUE reachability tasks

Using Python’s `random.Random(20261212)` and sv-benchmarks `7512b3bc7703`, we shuffled the sorted, deduplicated YAML paths in each named category’s set file in the category order below, drew globally distinct tasks round-robin after checking each YAML for an expected-TRUE `unreach-call.prp`, and ran its inputs, property and data model on Vereda `f5d93b817` (cached `origin/main`) with LLVM 23.1.6, `--incremental-bmc --k-induction`, two simultaneous runs and a 60-second wall limit including compilation.

Sample by category, in draw order. Arrays 8, ControlFlow 8, Heap 8, Loops 8, ProductLines 8, Recursive 8, Sequentialized 8, XCSP 8, Hardware 8, Combinations 7, ECA 7, Floats 7, AWS-C-Common 7, BusyBox 5, DeviceDriversLinux64 7, OpenBSD 1, uthash 7.

**Heap allocation and release were the first refusal on 16 of the 25 tasks that printed one (64%).** Fourteen named `malloc`, one `calloc`, and one `free`. Twelve of those 16 timed out. Recursion ranked second with four refusals, all on tasks that the base case ultimately proved.

## First refusal per task

| First reason | Tasks | Verdicts on those tasks | Counts by category | Example YAMLs |
| --- | ---: | --- | --- | --- |
| with an external call in the loop | 16 | Timeout 12, SUCCESSFUL 4 | uthash 7, BusyBox 5, DeviceDriversLinux64 2, OpenBSD 1, Heap 1 | `busybox-1.22.0/cut-3.yml`, `openbsd-6.2/if_etherip-fixed.yml` |
| through recursion | 4 | SUCCESSFUL 4 | Recursive 4 | `recursive-simple/fibo_5-1.yml`, `recursive-simple/fibo_25-2.yml` |
| a loop transition loading a pointer from a varying slot | 1 | SUCCESSFUL 1 | AWS-C-Common 1 | `aws-c-common/aws_hash_table_clean_up_harness.yml` |
| a loop transition writing an object that may hold pointers | 1 | SUCCESSFUL 1 | AWS-C-Common 1 | `aws-c-common/aws_byte_cursor_left_trim_pred_harness.yml` |
| needs one unnested loop, entered once | 1 | Timeout 1 | Arrays 1 | `array-crafted/xor4.yml` |
| with a lifetime-changing intrinsic llvm.trap | 1 | Timeout 1 | DeviceDriversLinux64 1 | `ldv-linux-3.14/linux-3.14_complex_emg_linux-kernel-locking-mutex_drivers-net-ethernet-broadcom-tg3.cil.yml` |
| with allocation in the loop or its calls | 1 | SIGABRT 1 | DeviceDriversLinux64 1 | `ldv-linux-3.14/linux-3.14_complex_emg_linux-alloc-spinlock_drivers-media-pci-saa7134-saa7134.cil.yml` |

The table counts a refusal even when bounded checking later proves the property. Only the first refusal from each run contributes. Example paths are relative to the benchmark C directory.

Across the 88 ILP32 and 32 LP64 runs, 68 proved TRUE, 51 timed out, and one aborted. Every returned verdict agreed with the YAML.

## Other observations

- A step explicitly returned inconclusive on 40 tasks. Of those, 26 timed out and 14 proved TRUE. None printed a refusal. Counts by category were Sequentialized 8, Hardware 7, Arrays 6, Combinations 6, Loops 4, AWS-C-Common 3, ECA 2, ProductLines 2 and Recursive 2.
- Base too slow (first base bound started and no first solve finished): 8 (Floats 2, DeviceDriversLinux64 2, Recursive 1, Loops 1, Combinations 1, XCSP 1).
  Of these, 2 timed out in the base walk and 6 inside the first base solver.
- First inductive solve still pending at timeout, with no earlier refusal or inconclusive result: 3 (ECA 3).

The remaining 44 tasks proved TRUE without a refusal or an explicitly inconclusive step. BusyBox and OpenBSD exhausted their eligible YAMLs. Counts describe this category-balanced sample. A less frequent refusal may be hidden behind the first one, and admission alone does not establish a proof.

## What admission requires

**External call in the loop.** An arbitrary loop-header state can already contain live heap objects and aliases. Allocation needs a fresh identity distinct from every prior live object, the appropriate initial contents (including zeroing for calloc), and the modeled failure outcome. Release must update liveness through every alias. The [heap freshness survey](2026-12-11-kinduction-heap-freshness.md) and [external-call census](2026-12-12-ldv-step-external-calls.md) track this work under #1440 and #1108.

**Recursion.** The Fibonacci examples make two recursive calls and combine their return values. An inductive summary would have to cover each child call, establish its base case, and relate arguments, returns and any effects at the parent. The [recursion survey](2026-12-11-induction-recursion.md) identifies general call-depth induction as unfiled. Issue #1485 covers a narrower tail-recursion transformation and does not cover branching Fibonacci.

**Pointer loaded from a varying slot.** The walker cannot identify the slot at the arbitrary header from which it must read the write target. A slot address computed in the loop can sometimes be proved invariant and reconstructed at entry. A genuinely varying slot needs a bound on all possible slots and pointees, including changes made by the loop. The [loaded-slot survey](2026-12-07-loop-loaded-slots.md) assigns invariant address reconstruction, symbolic slot objects and chains to #916. Its existing stability check includes pointer provenance.

**Write to an object that may hold pointers.** Havocing its bytes can lose the relationship between pointer bits and the objects they denote. Admission requires either a proof that the write range excludes every pointer-bearing byte or a memory abstraction that preserves all feasible pointer values and alias relationships after the write. The [pointer-write survey](2026-12-05-loop-pointer-writes.md) cites #377 for provenance-preserving havoc.

**One unnested loop, entered once.** Several call sites can reach the same loop body with different actual arguments and caller state. A sound step needs a separate entry context or a checked summary covering all such entries. Inlining a loop callee only helps when the resulting loops, arguments and write footprints can themselves be admitted. The [several-entry survey](2026-12-12-callee-loops-several-entries.md) discusses #1207 and #1134 for this restriction and cites #1616 for the narrower sequentialized scheduler proof.

**Lifetime-changing intrinsic.** The logged intrinsic is llvm.trap. The [sanitizer-trap survey](2026-12-11-induction-callee-ubsantrap.md) documents that the walker ends this path. Admission requires the induction call and write audits to agree with that execution behavior while preserving checks before the trap. Issue #1469 addressed llvm.ubsantrap, which also emits a check. No surveyed issue specifically covers llvm.trap.

**Stack allocation in the loop or its calls.** The rejected alloca is dma_addr in saa7134_pgtable_alloc. The step needs proof that a frame-local address and its provenance cannot escape to a later iteration, or an arbitrary-header model for any surviving aliases and lifetime effects. The [callee-local survey](2026-12-11-ldv-step-locals.md) relates this audit to #1587 and residual address-use cases to #1594. After the refusal this run resumed the base walk at bound 3 and aborted with “Dereferencing null expression handle”; its 34.78-second run produced no verdict.

## Run ledger

Elapsed seconds include compilation. The refusal column gives the exact diagnostic after the common `[INFO] Inductive step unavailable: ` prefix. A dash means no refusal was observed before exit or the deadline. For base timeouts, “walk” means the run never entered its first base solver and “solver” means it entered without recording completion. The inconclusive column records any explicit inconclusive step, including on tasks that eventually proved TRUE.

| Category | YAML | Data model | Verdict | Seconds | First refusal | Inconclusive | Base too slow |
| --- | --- | --- | --- | ---: | --- | --- | --- |
| Arrays | `array-patterns/array9_pattern.yml` | ILP32 | Timeout | 60.00 | — | yes | — |
| ControlFlow | `longjmp/68-longjmp_16-counting-local-one-method_true.yml` | LP64 | SUCCESSFUL | 0.15 | — | — | — |
| Heap | `ldv-regression/test10.yml` | ILP32 | SUCCESSFUL | 0.28 | — | — | — |
| Loops | `nla-digbench-scaling/divbin_valuebound20.yml` | ILP32 | SUCCESSFUL | 0.85 | — | yes | — |
| ProductLines | `product-lines/minepump_spec3_product45.cil.yml` | ILP32 | SUCCESSFUL | 0.36 | — | — | — |
| Recursive | `recursive-simple/fibo_5-1.yml` | ILP32 | SUCCESSFUL | 0.15 | unsupported: k-induction through recursion | — | — |
| Sequentialized | `seq-mthreaded/pals_STARTPALS_Triplicated.ufo.BOUNDED-10.pals.yml` | ILP32 | SUCCESSFUL | 0.81 | — | yes | — |
| XCSP | `xcsp/aim-100-2-0-unsat-1.yml` | ILP32 | SUCCESSFUL | 0.45 | — | — | — |
| Hardware | `hardware-verification-bv/btor2c-lazyMod.cal6.yml` | LP64 | Timeout | 60.00 | — | yes | — |
| Combinations | `combinations/Problem05_label49+token_ring.13.cil-2.yml` | ILP32 | Timeout | 60.00 | — | yes | — |
| ECA | `eca-rers2012/Problem11_label22.yml` | ILP32 | Timeout | 60.00 | — | yes | — |
| Floats | `neural-networks/step_1_safe.c-amalgamation.yml` | ILP32 | SUCCESSFUL | 0.15 | — | — | — |
| AWS-C-Common | `aws-c-common/aws_hash_table_clean_up_harness.yml` | LP64 | SUCCESSFUL | 1.42 | unsupported: a loop transition loading a pointer from a varying slot | — | — |
| BusyBox | `busybox-1.22.0/cut-3.yml` | LP64 | Timeout | 60.00 | unsupported: k-induction with an external call in the loop: malloc | — | — |
| DeviceDriversLinux64 | `ldv-linux-3.14/linux-3.14_complex_emg_linux-kernel-locking-mutex_drivers-net-ethernet-broadcom-tg3.cil.yml` | LP64 | Timeout | 60.00 | unsupported: k-induction with a lifetime-changing intrinsic llvm.trap | — | — |
| OpenBSD | `openbsd-6.2/if_etherip-fixed.yml` | LP64 | Timeout | 60.00 | unsupported: k-induction with an external call in the loop: free | — | — |
| uthash | `uthash-2.0.2/uthash_SAX_test5-1.yml` | ILP32 | SUCCESSFUL | 0.21 | unsupported: k-induction with an external call in the loop: malloc | — | — |
| Arrays | `array-patterns/array5_pattern.yml` | ILP32 | Timeout | 60.00 | — | yes | — |
| ControlFlow | `locks/test_locks_13.yml` | ILP32 | SUCCESSFUL | 0.18 | — | — | — |
| Heap | `ldv-sets/test_mutex_unbounded-1.yml` | ILP32 | Timeout | 60.00 | unsupported: k-induction with an external call in the loop: malloc | — | — |
| Loops | `nla-digbench/lcm1.yml` | ILP32 | Timeout | 60.00 | — | yes | — |
| ProductLines | `product-lines/minepump_spec2_product31.cil.yml` | ILP32 | SUCCESSFUL | 0.25 | — | — | — |
| Recursive | `recursified_nla-digbench/recursified_fermat2-ll.yml` | ILP32 | Timeout | 60.00 | — | — | solver |
| Sequentialized | `seq-mthreaded-reduced/pals_lcr.4.ufo.BOUNDED-8.pals.c.v+nlh-reducer.yml` | ILP32 | SUCCESSFUL | 0.78 | — | yes | — |
| XCSP | `xcsp/Dubois-024.yml` | ILP32 | SUCCESSFUL | 0.29 | — | — | — |
| Hardware | `hardware-verification-bv/btor2c-lazyMod.rushhour.3.prop1-func-interl.yml` | LP64 | Timeout | 60.00 | — | yes | — |
| Combinations | `combinations/gcd_1+newton_2_4.yml` | ILP32 | SUCCESSFUL | 31.86 | — | yes | — |
| ECA | `eca-rers2012/Problem15_label56.yml` | ILP32 | Timeout | 60.00 | — | — | — |
| Floats | `neural-networks/poly_16_16_thresh_2_safe.c-amalgamation.yml` | ILP32 | Timeout | 60.00 | — | — | solver |
| AWS-C-Common | `aws-c-common/aws_byte_cursor_eq_c_str_ignore_case_harness.yml` | LP64 | SUCCESSFUL | 0.61 | — | yes | — |
| BusyBox | `busybox-1.22.0/stty-2.yml` | LP64 | Timeout | 60.00 | unsupported: k-induction with an external call in the loop: malloc | — | — |
| DeviceDriversLinux64 | `ldv-consumption/32_7a_cilled_linux-3.8-rc1-32_7a-drivers--net--ethernet--sfc--sfc.ko-ldv_main0_sequence_infinite_withcheck_stateful.cil.out.yml` | LP64 | Timeout | 60.00 | — | — | walk |
| uthash | `uthash-2.0.2/uthash_JEN_nondet_test4-3.yml` | ILP32 | Timeout | 60.00 | unsupported: k-induction with an external call in the loop: malloc | — | — |
| Arrays | `array-tiling/nr5.yml` | ILP32 | Timeout | 60.00 | — | yes | — |
| ControlFlow | `locks/test_locks_7.yml` | ILP32 | SUCCESSFUL | 0.18 | — | — | — |
| Heap | `memsafety-sanity/alloca-nonnull-assert.yml` | LP64 | SUCCESSFUL | 0.17 | — | — | — |
| Loops | `loops/trex02-1.yml` | ILP32 | SUCCESSFUL | 0.19 | — | — | — |
| ProductLines | `product-lines/minepump_spec4_product30.cil.yml` | ILP32 | SUCCESSFUL | 0.40 | — | — | — |
| Recursive | `recursive-simple/id_i15_o15-1.yml` | ILP32 | SUCCESSFUL | 0.17 | — | — | — |
| Sequentialized | `seq-mthreaded-reduced/pals_lcr.4.ufo.BOUNDED-8.pals.c.v+sep-reducer.yml` | ILP32 | SUCCESSFUL | 0.82 | — | yes | — |
| XCSP | `xcsp/Haystacks-08.yml` | ILP32 | SUCCESSFUL | 30.93 | — | — | — |
| Hardware | `hardware-verification-bv/btor2c-lazyMod.cal16.yml` | LP64 | SUCCESSFUL | 0.21 | — | — | — |
| Combinations | `combinations/Problem05_label49+token_ring.09.cil-1.yml` | ILP32 | Timeout | 60.00 | — | yes | — |
| ECA | `eca-rers2012/Problem18_label43.yml` | ILP32 | SUCCESSFUL | 6.48 | — | — | — |
| Floats | `float-benchs/interpolation2.c.v+nlh-reducer.yml` | ILP32 | SUCCESSFUL | 1.77 | — | — | — |
| AWS-C-Common | `aws-c-common/aws_byte_cursor_left_trim_pred_harness.yml` | LP64 | SUCCESSFUL | 0.85 | unsupported: a loop transition writing an object that may hold pointers | — | — |
| BusyBox | `busybox-1.22.0/expand-2.yml` | LP64 | Timeout | 60.00 | unsupported: k-induction with an external call in the loop: malloc | — | — |
| DeviceDriversLinux64 | `ldv-linux-3.4-simple/32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--media--rc--keymaps--rc-snapstream-firefly.ko-ldv_main0_sequence_infinite_withcheck_stateful.cil.out.yml` | LP64 | SUCCESSFUL | 0.17 | — | — | — |
| uthash | `uthash-2.0.2/uthash_SAX_nondet_test4-3.yml` | ILP32 | Timeout | 60.00 | unsupported: k-induction with an external call in the loop: malloc | — | — |
| Arrays | `array-crafted/xor4.yml` | ILP32 | Timeout | 60.00 | unsupported: k-induction needs one unnested loop, entered once | — | — |
| ControlFlow | `longjmp/68-longjmp_14-counting-return-one-method_true.yml` | LP64 | SUCCESSFUL | 0.18 | — | — | — |
| Heap | `firmware-common-simple/enum_int_cast.yml` | LP64 | SUCCESSFUL | 0.17 | — | — | — |
| Loops | `loop-lit/gr2006.yml` | ILP32 | SUCCESSFUL | 0.18 | — | — | — |
| ProductLines | `product-lines/minepump_spec5_product06.cil.yml` | ILP32 | SUCCESSFUL | 0.22 | — | — | — |
| Recursive | `recursive-simple/fibo_25-2.yml` | ILP32 | SUCCESSFUL | 0.97 | unsupported: k-induction through recursion | — | — |
| Sequentialized | `seq-mthreaded-reduced/pals_opt-floodmax.3.ufo.UNBOUNDED.pals.c.v+lhb-reducer.yml` | ILP32 | SUCCESSFUL | 1.17 | — | yes | — |
| XCSP | `xcsp/Dubois-045.yml` | ILP32 | SUCCESSFUL | 0.35 | — | — | — |
| Hardware | `hardware-verification-bv/btor2c-lazyMod.cal2.yml` | LP64 | Timeout | 60.00 | — | yes | — |
| Combinations | `combinations/pals_lcr.6.ufo.BOUNDED-12.pals+Problem12_label05.yml` | ILP32 | Timeout | 60.00 | — | yes | — |
| ECA | `eca-rers2012/Problem05_label54.yml` | ILP32 | SUCCESSFUL | 3.37 | — | — | — |
| Floats | `float-benchs/Rump_double.yml` | ILP32 | SUCCESSFUL | 0.17 | — | — | — |
| AWS-C-Common | `aws-c-common/aws_byte_cursor_eq_c_str_harness.yml` | LP64 | SUCCESSFUL | 1.10 | — | yes | — |
| BusyBox | `busybox-1.22.0/basename-2.yml` | LP64 | Timeout | 60.00 | unsupported: k-induction with an external call in the loop: malloc | — | — |
| DeviceDriversLinux64 | `ldv-linux-4.2-rc1/linux-4.2-rc1.tar.xz-43_2a-drivers--tty--serial--jsm--jsm.ko-entry_point.cil.out.yml` | LP64 | Timeout | 60.00 | unsupported: k-induction with an external call in the loop: calloc | — | — |
| uthash | `uthash-2.0.2/uthash_SAX_nondet_test2-2.yml` | ILP32 | Timeout | 60.00 | unsupported: k-induction with an external call in the loop: malloc | — | — |
| Arrays | `array-crafted/zero_sum3.yml` | ILP32 | Timeout | 60.00 | — | yes | — |
| ControlFlow | `infeasible-control-flow/unreach_branch2.yml` | ILP32 | SUCCESSFUL | 0.14 | — | — | — |
| Heap | `ldv-regression/test29-2.yml` | ILP32 | SUCCESSFUL | 0.14 | — | — | — |
| Loops | `nla-digbench/fermat2-ll.yml` | ILP32 | Timeout | 60.00 | — | — | solver |
| ProductLines | `product-lines/minepump_spec4_product51.cil.yml` | ILP32 | Timeout | 60.00 | — | yes | — |
| Recursive | `recursified_nla-digbench/recursified_egcd-ll.yml` | ILP32 | Timeout | 60.00 | — | yes | — |
| Sequentialized | `seq-mthreaded-reduced/pals_floodmax.3.ufo.BOUNDED-6.pals.c.v+cfa-reducer.yml` | ILP32 | SUCCESSFUL | 0.59 | — | yes | — |
| XCSP | `xcsp/Dubois-018.yml` | ILP32 | SUCCESSFUL | 0.19 | — | — | — |
| Hardware | `hardware-verification-bv/btor2c-lazyMod.mcs.1.prop1-func-interl.yml` | LP64 | Timeout | 60.00 | — | yes | — |
| Combinations | `combinations/gcd_2+newton_2_3.yml` | ILP32 | Timeout | 60.00 | — | yes | — |
| ECA | `eca-rers2012/Problem17_label24.yml` | ILP32 | Timeout | 60.00 | — | — | — |
| Floats | `neural-networks/softsign_w4_r4_case_0_safe.c-amalgamation.yml` | ILP32 | SUCCESSFUL | 2.65 | — | — | — |
| AWS-C-Common | `aws-c-common/sliced_aws_byte_cursor_compare_lookup_harness.yml` | LP64 | SUCCESSFUL | 6.05 | — | yes | — |
| BusyBox | `busybox-1.22.0/wc-2.yml` | LP64 | Timeout | 60.00 | unsupported: k-induction with an external call in the loop: malloc | — | — |
| DeviceDriversLinux64 | `ldv-linux-4.2-rc1/linux-4.2-rc1.tar.xz-32_7a-drivers--md--dm-thin-pool.ko-entry_point.cil.out.yml` | LP64 | Timeout | 60.00 | unsupported: k-induction with an external call in the loop: malloc | — | — |
| uthash | `uthash-2.0.2/uthash_SAX_test4-1.yml` | ILP32 | SUCCESSFUL | 0.17 | unsupported: k-induction with an external call in the loop: malloc | — | — |
| Arrays | `array-examples/data_structures_set_multi_proc_trivial_ground.yml` | ILP32 | SUCCESSFUL | 0.18 | — | — | — |
| ControlFlow | `locks/test_locks_8.yml` | ILP32 | SUCCESSFUL | 0.15 | — | — | — |
| Heap | `ldv-regression/test_union.yml` | ILP32 | SUCCESSFUL | 0.13 | — | — | — |
| Loops | `loop-lit/hh2012-ex3.yml` | ILP32 | SUCCESSFUL | 0.14 | — | — | — |
| ProductLines | `product-lines/minepump_spec1_product63.cil.yml` | ILP32 | Timeout | 60.00 | — | yes | — |
| Recursive | `recursive-simple/fibo_2calls_8-1.yml` | ILP32 | SUCCESSFUL | 0.14 | unsupported: k-induction through recursion | — | — |
| Sequentialized | `seq-mthreaded/pals_opt-floodmax.4.ufo.BOUNDED-8.pals.yml` | ILP32 | SUCCESSFUL | 13.66 | — | yes | — |
| XCSP | `xcsp/aim-200-2-0-unsat-2.yml` | ILP32 | SUCCESSFUL | 0.31 | — | — | — |
| Hardware | `hardware-verification-bv/btor2c-lazyMod.bakery.7.prop1-back-serstep.yml` | LP64 | Timeout | 60.00 | — | yes | — |
| Combinations | `combinations/Problem05_label45+token_ring.03.cil-2.yml` | ILP32 | Timeout | 60.00 | — | yes | — |
| ECA | `eca-rers2012/Problem15_label12.yml` | ILP32 | Timeout | 60.00 | — | — | — |
| Floats | `floats-cdfpl/square_7.yml` | ILP32 | Timeout | 60.00 | — | — | solver |
| AWS-C-Common | `aws-c-common/aws_byte_buf_write_be32_harness.yml` | LP64 | SUCCESSFUL | 0.26 | — | — | — |
| DeviceDriversLinux64 | `ldv-linux-3.14/linux-3.14_complex_emg_linux-alloc-spinlock_drivers-media-pci-saa7134-saa7134.cil.yml` | LP64 | SIGABRT | 34.78 | unsupported: k-induction with allocation in the loop or its calls: saa7134_pgtable_alloc: dma_addr | — | — |
| uthash | `uthash-2.0.2/uthash_FNV_test2-1.yml` | ILP32 | SUCCESSFUL | 0.17 | unsupported: k-induction with an external call in the loop: malloc | — | — |
| Arrays | `array-patterns/array21_pattern.yml` | ILP32 | Timeout | 60.00 | — | yes | — |
| ControlFlow | `ntdrivers/diskperf.i.cil-1.yml` | ILP32 | SUCCESSFUL | 0.33 | — | — | — |
| Heap | `ldv-regression/sizeofparameters_test.yml` | ILP32 | SUCCESSFUL | 0.13 | — | — | — |
| Loops | `nla-digbench-scaling/dijkstra-u_valuebound1.yml` | ILP32 | SUCCESSFUL | 0.34 | — | yes | — |
| ProductLines | `product-lines/minepump_spec1_product29.cil.yml` | ILP32 | SUCCESSFUL | 0.18 | — | — | — |
| Recursive | `recursive-simple/fibo_2calls_25-2.yml` | ILP32 | SUCCESSFUL | 0.89 | unsupported: k-induction through recursion | — | — |
| Sequentialized | `seq-mthreaded-reduced/pals_opt-floodmax.3.ufo.BOUNDED-6.pals.c.v+nlh-reducer.yml` | ILP32 | SUCCESSFUL | 0.44 | — | yes | — |
| XCSP | `xcsp/aim-100-1-6-unsat-3.yml` | ILP32 | SUCCESSFUL | 0.22 | — | — | — |
| Hardware | `hardware-verification-bv/btor2c-lazyMod.fischer.6.prop1-back-serstep.yml` | LP64 | Timeout | 60.00 | — | yes | — |
| Combinations | `combinations/square_7+soft_float_3a.c.cil.yml` | ILP32 | Timeout | 60.00 | — | — | solver |
| ECA | `eca-rers2012/Problem11_label52.yml` | ILP32 | Timeout | 60.00 | — | yes | — |
| Floats | `neural-networks/sqrt_1_safe.c-amalgamation.yml` | ILP32 | SUCCESSFUL | 0.25 | — | — | — |
| AWS-C-Common | `aws-c-common/aws_array_list_copy_harness.yml` | LP64 | SUCCESSFUL | 1.12 | — | — | — |
| DeviceDriversLinux64 | `ldv-linux-3.14/linux-3.14_linux-alloc-spinlock_drivers-net-ethernet-intel-ixgbe-ixgbe.cil.yml` | LP64 | Timeout | 60.00 | — | — | walk |
| uthash | `uthash-2.0.2/uthash_JEN_test5-2.yml` | ILP32 | SUCCESSFUL | 0.19 | unsupported: k-induction with an external call in the loop: malloc | — | — |
| Arrays | `array-tiling/pr3.yml` | ILP32 | Timeout | 60.00 | — | yes | — |
| ControlFlow | `unsignedintegeroverflow-sas23/distance_through_overflow.yml` | ILP32 | SUCCESSFUL | 0.17 | — | — | — |
| Heap | `ldv-regression/test30-1.yml` | ILP32 | SUCCESSFUL | 0.14 | — | — | — |
| Loops | `nla-digbench-scaling/geo3-ll_unwindbound5.yml` | ILP32 | Timeout | 60.00 | — | yes | — |
| ProductLines | `product-lines/email_spec4_product28.cil.yml` | ILP32 | SUCCESSFUL | 0.24 | — | — | — |
| Recursive | `recursified_loop-invariants/recursified_linear-inequality-inv-a.yml` | ILP32 | SUCCESSFUL | 11.99 | — | yes | — |
| Sequentialized | `seq-mthreaded/pals_STARTPALS_Triplicated.ufo.UNBOUNDED.pals.yml` | ILP32 | Timeout | 60.00 | — | yes | — |
| XCSP | `xcsp/Haystacks-12.yml` | ILP32 | Timeout | 60.00 | — | — | solver |
| Hardware | `hardware-verification-bv/btor2c-lazyMod.pgm_protocol.5.prop2-func-interl.yml` | LP64 | Timeout | 60.00 | — | yes | — |


Follow-up issues: #1631 (the saa7134 abort). Heap allocation and release stay in #1108 and #1440; recursion in #1485 and the recursion survey; llvm.trap in #1469.
