# Scanf-family calls and the first inductive-step refusal

On main `bd20445e`, BusyBox `stty-2.yml` timed out on reachability after the step refused `malloc`. It was the only eligible reachability task. No first refusal named a scanf-family call or format. Main's `inductiveStep` in `src/driver/main.cpp` returns immediately for `valid-memsafety`, before it audits loop calls. Extending the scanf write audit therefore cannot help the memory-safety runs through this step.

## Population and local sample

At sv-benchmarks `7512b3bc770`, we searched the C and preprocessed inputs in busybox-1.22.0, coreutils-v8.31, openbsd-6.2, loops and the sibling loop-* directories for scanf-family calls, including the variadic-list names. We inspected the matches to exclude prototypes, checked the YAML input binding and counted each requested property once. OpenBSD and the loop directories contributed zero. The five BusyBox tasks in the [earlier census](2026-12-12-step-refusals-census.md) were selected by reachability property without requiring a scanf call.

| Suite | Eligible YAML/property pairs | Measured |
| --- | ---: | ---: |
| BusyBox | 4 | 4 |
| Coreutils | 104 | 56 |

The 60-run limit leaves 48 Coreutils memory-safety verdicts unmeasured. We included all eligible BusyBox properties, then cycled through the Coreutils utility names alphabetically. Within each utility we took the `_ok.c` variant first and the other filenames in lexical order. The ledger identifies the full measured sample.

BusyBox `stty` reads hexadecimal integers and character counts with literal formats. The date parsing code in `touch` uses numeric and character conversions, including offsets into a format literal. The Coreutils sources contain two `sscanf` calls in mount-table parsing with constant formats. Their `%*s` conversions suppress assignment. The pointer conversion, allocating, positional and va_list forms do not occur at these call sites.

## Baseline measurements

Each run used the YAML property and LP64 model, LLVM 23, `--incremental-bmc --k-induction`, and a 60-second kill deadline including compilation. Two verifiers ran at a time. Elapsed times include local build and test contention.

Main returned 1 FALSE_DEREF, 59 TIMEOUT. Definitive answers (1) took 5.06 seconds in total. 0 definitive answers differed from the YAML verdict or subproperty. The observed first external refusal was allocation (one); scanf accounted for zero. No verifier change or new regression twin was warranted. There is no candidate timing or paired verdict delta.

## Per-property ledger

Each task name is relative to the benchmark C directory. A dash means the run emitted no step refusal before exit or timeout.

| YAML | Property | Expected | Main | Seconds | First step refusal |
| --- | --- | --- | --- | ---: | --- |
| `busybox-1.22.0/stty-2.yml` | unreach-call | TRUE | TIMEOUT | 60.01 | unsupported: k-induction with an external call in the loop: malloc |
| `busybox-1.22.0/stty-2.yml` | valid-memsafety | TRUE | TIMEOUT | 60.01 | — |
| `busybox-1.22.0/stty-3.yml` | valid-memsafety | FALSE_DEREF | FALSE_DEREF | 5.06 | — |
| `busybox-1.22.0/touch-2.yml` | valid-memsafety | FALSE_DEREF | TIMEOUT | 60.01 | — |
| `coreutils-v8.31/comm_3args_ok.yml` | valid-memsafety | TRUE | TIMEOUT | 60.00 | — |
| `coreutils-v8.31/csplit_3args_ok.yml` | valid-memsafety | TRUE | TIMEOUT | 60.01 | — |
| `coreutils-v8.31/cut_3args_ok.yml` | valid-memsafety | TRUE | TIMEOUT | 60.00 | — |
| `coreutils-v8.31/env_3args_ok.yml` | valid-memsafety | TRUE | TIMEOUT | 60.01 | — |
| `coreutils-v8.31/join_3args_ok.yml` | valid-memsafety | TRUE | TIMEOUT | 60.01 | — |
| `coreutils-v8.31/ln_3args_ok.yml` | valid-memsafety | TRUE | TIMEOUT | 60.01 | — |
| `coreutils-v8.31/nl_3args_ok.yml` | valid-memsafety | TRUE | TIMEOUT | 60.01 | — |
| `coreutils-v8.31/od_3args_ok.yml` | valid-memsafety | TRUE | TIMEOUT | 60.01 | — |
| `coreutils-v8.31/split_3args_ok.yml` | valid-memsafety | TRUE | TIMEOUT | 60.01 | — |
| `coreutils-v8.31/uniq_3args_ok.yml` | valid-memsafety | TRUE | TIMEOUT | 60.01 | — |
| `coreutils-v8.31/comm_3args_klee-sa_ko_243_infer_nd.yml` | valid-memsafety | FALSE_DEREF | TIMEOUT | 60.01 | — |
| `coreutils-v8.31/csplit_3args_klee-sa_ko_1318-1332_csa_nd.yml` | valid-memsafety | FALSE_DEREF | TIMEOUT | 60.00 | — |
| `coreutils-v8.31/cut_3args_klee-sa_ko_358_csa_nd.yml` | valid-memsafety | FALSE_DEREF | TIMEOUT | 60.00 | — |
| `coreutils-v8.31/env_3args_klee-sa_ko_617-835_csa_nd.yml` | valid-memsafety | FALSE_DEREF | TIMEOUT | 60.00 | — |
| `coreutils-v8.31/join_3args_klee-sa_ko_273-295-314_csa_nd.yml` | valid-memsafety | FALSE_DEREF | TIMEOUT | 60.00 | — |
| `coreutils-v8.31/ln_3args_klee-sa_ko_147_csa_nd.yml` | valid-memsafety | FALSE_DEREF | TIMEOUT | 60.00 | — |
| `coreutils-v8.31/nl_3args_klee-sa_ko_172-232_csa_nd.yml` | valid-memsafety | FALSE_DEREF | TIMEOUT | 60.00 | — |
| `coreutils-v8.31/od_3args_klee-sa_ko_1229_csa_infer_nd.yml` | valid-memsafety | FALSE_DEREF | TIMEOUT | 60.00 | — |
| `coreutils-v8.31/split_3args_klee-sa_ko_176-653_csa_nd.yml` | valid-memsafety | FALSE_DEREF | TIMEOUT | 60.00 | — |
| `coreutils-v8.31/uniq_3args_klee-sa_ko_257-267-292_csa_nd.yml` | valid-memsafety | FALSE_DEREF | TIMEOUT | 60.00 | — |
| `coreutils-v8.31/comm_3args_klee-sa_ko_243_infer_uaf.yml` | valid-memsafety | FALSE_DEREF | TIMEOUT | 60.00 | — |
| `coreutils-v8.31/csplit_3args_klee-sa_ko_1318-1332_csa_uaf.yml` | valid-memsafety | FALSE_DEREF | TIMEOUT | 60.00 | — |
| `coreutils-v8.31/cut_3args_klee-sa_ko_358_csa_uaf.yml` | valid-memsafety | FALSE_DEREF | TIMEOUT | 60.00 | — |
| `coreutils-v8.31/env_3args_klee-sa_ko_617-835_csa_uaf.yml` | valid-memsafety | FALSE_DEREF | TIMEOUT | 60.00 | — |
| `coreutils-v8.31/join_3args_klee-sa_ko_273-295-314_csa_uaf.yml` | valid-memsafety | FALSE_DEREF | TIMEOUT | 60.00 | — |
| `coreutils-v8.31/ln_3args_klee-sa_ko_147_csa_uaf.yml` | valid-memsafety | FALSE_DEREF | TIMEOUT | 60.00 | — |
| `coreutils-v8.31/nl_3args_klee-sa_ko_172-232_csa_uaf.yml` | valid-memsafety | FALSE_DEREF | TIMEOUT | 60.00 | — |
| `coreutils-v8.31/od_3args_klee-sa_ko_1229_csa_infer_uaf.yml` | valid-memsafety | FALSE_DEREF | TIMEOUT | 60.00 | — |
| `coreutils-v8.31/split_3args_klee-sa_ko_176-653_csa_uaf.yml` | valid-memsafety | FALSE_DEREF | TIMEOUT | 60.00 | — |
| `coreutils-v8.31/uniq_3args_klee-sa_ko_257-267-292_csa_uaf.yml` | valid-memsafety | FALSE_DEREF | TIMEOUT | 60.00 | — |
| `coreutils-v8.31/csplit_3args_klee-sa_ko_1332_csa_nd.yml` | valid-memsafety | FALSE_DEREF | TIMEOUT | 60.00 | — |
| `coreutils-v8.31/cut_3args_klee-sa_ko_368_infer_nd.yml` | valid-memsafety | FALSE_DEREF | TIMEOUT | 60.00 | — |
| `coreutils-v8.31/env_3args_klee-sa_ko_760_infer_nd.yml` | valid-memsafety | FALSE_DEREF | TIMEOUT | 60.00 | — |
| `coreutils-v8.31/join_3args_klee-sa_ko_473-810_csa_nd.yml` | valid-memsafety | FALSE_DEREF | TIMEOUT | 60.00 | — |
| `coreutils-v8.31/ln_3args_klee-sa_ko_158_csa_infer_nd.yml` | valid-memsafety | FALSE_DEREF | TIMEOUT | 60.00 | — |
| `coreutils-v8.31/nl_3args_klee-sa_ko_365_csa_infer_nd.yml` | valid-memsafety | FALSE_DEREF | TIMEOUT | 60.00 | — |
| `coreutils-v8.31/od_3args_klee-sa_ko_496_csa_nd.yml` | valid-memsafety | FALSE_DEREF | TIMEOUT | 60.00 | — |
| `coreutils-v8.31/split_3args_klee-sa_ko_235_csa_nd.yml` | valid-memsafety | FALSE_DEREF | TIMEOUT | 60.00 | — |
| `coreutils-v8.31/uniq_3args_klee-sa_ko_292_csa_infer_nd.yml` | valid-memsafety | FALSE_DEREF | TIMEOUT | 60.01 | — |
| `coreutils-v8.31/csplit_3args_klee-sa_ko_1332_csa_uaf.yml` | valid-memsafety | FALSE_DEREF | TIMEOUT | 60.00 | — |
| `coreutils-v8.31/cut_3args_klee-sa_ko_368_infer_uaf.yml` | valid-memsafety | FALSE_DEREF | TIMEOUT | 60.00 | — |
| `coreutils-v8.31/env_3args_klee-sa_ko_760_infer_uaf.yml` | valid-memsafety | FALSE_DEREF | TIMEOUT | 60.00 | — |
| `coreutils-v8.31/join_3args_klee-sa_ko_473-810_csa_uaf.yml` | valid-memsafety | FALSE_DEREF | TIMEOUT | 60.00 | — |
| `coreutils-v8.31/ln_3args_klee-sa_ko_158_csa_infer_uaf.yml` | valid-memsafety | FALSE_DEREF | TIMEOUT | 60.00 | — |
| `coreutils-v8.31/nl_3args_klee-sa_ko_365_infer_uaf.yml` | valid-memsafety | FALSE_DEREF | TIMEOUT | 60.00 | — |
| `coreutils-v8.31/od_3args_klee-sa_ko_496_csa_uaf.yml` | valid-memsafety | FALSE_DEREF | TIMEOUT | 60.00 | — |
| `coreutils-v8.31/split_3args_klee-sa_ko_235_csa_uaf.yml` | valid-memsafety | FALSE_DEREF | TIMEOUT | 60.00 | — |
| `coreutils-v8.31/uniq_3args_klee-sa_ko_292_csa_infer_uaf.yml` | valid-memsafety | FALSE_DEREF | TIMEOUT | 60.00 | — |
| `coreutils-v8.31/csplit_3args_klee-sa_ko_1366-1317-1319-1334_csa_nd.yml` | valid-memsafety | FALSE_DEREF | TIMEOUT | 60.00 | — |
| `coreutils-v8.31/cut_3args_klee-sa_ko_462-471_csa_infer_nd.yml` | valid-memsafety | FALSE_DEREF | TIMEOUT | 60.00 | — |
| `coreutils-v8.31/env_3args_klee-sa_ko_775_infer_nd.yml` | valid-memsafety | FALSE_DEREF | TIMEOUT | 60.00 | — |
| `coreutils-v8.31/join_3args_klee-sa_ko_489_csa_infer_nd.yml` | valid-memsafety | FALSE_DEREF | TIMEOUT | 60.00 | — |
| `coreutils-v8.31/ln_3args_klee-sa_ko_194-351_csa_nd.yml` | valid-memsafety | FALSE_DEREF | TIMEOUT | 60.00 | — |
| `coreutils-v8.31/nl_3args_klee-sa_ko_543_infer_nd.yml` | valid-memsafety | FALSE_DEREF | TIMEOUT | 60.00 | — |
| `coreutils-v8.31/od_3args_klee-sa_ko_639-694_csa_nd.yml` | valid-memsafety | FALSE_DEREF | TIMEOUT | 60.00 | — |
| `coreutils-v8.31/split_3args_klee-sa_ko_660-688_csa_nd.yml` | valid-memsafety | FALSE_DEREF | TIMEOUT | 60.00 | — |

Follow-up issues: #1650 (the step for memory-safety properties); allocation in the step is #1108 and #1440, postponed. The 48 unmeasured Coreutils memory-safety properties cannot reach the step until #1650.
