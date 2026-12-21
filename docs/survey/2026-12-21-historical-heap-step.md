# Historical heap step investigation

The nightly diagnostic does not identify missing heap-content invariants. In this tree it is set only when an instruction outside `coversHistory` may observe an older allocation, and that observation is feasible in the hypothesis. The driver refuses the unfinished transition before querying its property obligations.

Searching all nightly log archives against LDV rows of the gap table found 133 matching tasks: 126 unreach-call, five no-overflow, and two valid-memsafety. The history sample is restricted to the 126 unreach-call entries, because this change concerns reachability induction. It uses sorted task names at indices floor(i*N/20), for i from 0 through 19. The control sample uses sorted nonhistorical LDV reachability gaps and stride floor(N/20), truncated to 20. Runs use the YAML input, data model and reachability property from each task directory, explicit incremental BMC and k-induction, a 300-second kill timeout and an 8 GiB address-space limit.

Initial current-tree traces locate refusals at atomic bit operations (`set_bit`, `clear_bit`) and bodyless synthetic unknown callback targets, including runtime power-management callbacks and `ssb_read32`. Atomic operations need coverage; callbacks also need their target invariant retained. In addition to the early instruction guard, opaque calls have a separate historical-reachability obligation. A complete static target set can make the unknown callback arm infeasible without modeling an opaque call on historical memory.

The ESBMC reference in `src/pointer-analysis/andersen.cpp` keys allocations by site, merging loop generations for points-to purposes. Its `value_set.cpp` similarly constructs dynamic objects from allocation locations. These are alias abstractions, not evidence that all generations have equal contents. Vereda already associates historical rows with allocation sites in `historyPartitions` and independently abstracts each historical scalar load in `memoryAccess`. Replacing independent loads with shared site bytes without a separately established invariant would strengthen assumptions unsoundly.

## Shapes in the located refusals

The driver event loops retain device, file, and command state across callbacks. These examples are not uniformly a list append on every iteration.

| Shape | Examples | First missing observation |
|---|---|---|
| Queue/private state reached through retained pointers | `uli526x`: `netdev_queue.state`; `pg`: `file.private_data` leading to `pg.access` | Two integer atomic bit updates |
| Retained command buffer | `scsi_tgt`: `scsi_cmnd.sense_buffer` | Object-size query; after admission, the host's transfer-response callback |
| String and registered-format list state | `binfmt_misc`: `linux_binprm.interp`, then `entries` traversal | Bodyless `strrchr` |
| Device/callback pointer chains | `macb`, `b44`, `ipg`, `sis900` | Four synthetic unresolved callback targets |

The `pg` source stores a pointer derived from its static device array in `file.private_data`. The arbitrary step can lose that relationship; a historical observation need not mean the actual flag cell itself was freshly allocated on each iteration. The atomic model remains conservative without recovering the relationship.

Only eight of the twenty selected historical tasks reach a located historical refusal on this tree within the limits. The other twelve time out or exhaust address space before that diagnosis. The inventory describes the archived run, not a claim that every current-tree run reaches the same stop.

## Sequential atomic observations

The smallest useful extension covers integer atomic loads, stores, read-modify-write operations, and compare-exchange in sequential unreach-call induction. It shares ordinary loads' historical-read abstraction: the old value is fresh at every observation whenever the address has a historical tag. The operation then computes its normal result and update. Compare-exchange keeps the relationship between its returned old value and success flag within that one observation. Neither the updated row nor any prior read constrains a later historical observation.

This overapproximates a concrete execution: choose the fresh integer to be the value of the particular concrete generation addressed at that observation. A normal concrete address retains the original memory encoding. The existing `coversHistory` checks exclude concurrent execution, sequential thread-prefix mode, and non-reachability properties before admitting these operations. Pointer atomics and floating-point atomics retain their conservative refusal.

The atomic extension establishes no cross-generation integer field invariant. It lets the step conclude when the proof needs only a scalar fact independent of historical contents, including a mask of an old atomic value.

The regression programs allocate a node on each iteration and access the preceding node atomically. Two safe cases mask the result of fetch-or and compare-exchange. Their false twins initialize an earlier generation with a bad value and observe it in the next iteration. A further false case stores and loads an atomic value in an earlier allocation. All native runs use a defined nondeterministic harness taking three iterations and a defined `reach_error` implementation; ASan and UBSan are enabled. LeakSanitizer is disabled because ptrace-based thread inspection is unavailable on this machine.

## Object-size queries

The sample also exposes an `llvm.objectsize` intrinsic in `copy_from_user`. A remaining intrinsic is already lowered by the encoder exactly as LLVM lowers an unknown static object size: zero for the minimum query and all ones for the maximum. It does not observe pointer identity or read the summary extent. The reachability step can therefore admit it unchanged. This differs from the realloc model's `__vereda_object_size`, which reads an extent and must refresh the result for historical objects.

The regression's noinline helper retains an unknown object-size query on the preceding iteration's node. The safe case checks the maximum unknown-size result; its false twin fails in the second iteration. Native sanitizer runs agree with both expectations.

## Callback target investigation

An experimental restriction of historical function-pointer loads to complete exact static target sets did not demonstrate a new proof: the candidate callback regressions already proved on the unchanged binary, including a check of the callback's identity. The existing pipeline already retains enough target information in these cases. That additional mechanism and its redundant tests are not included. Truly opaque calls still retain their mandatory historical-reachability obligation.

## Validation

Three safe regressions change from UNKNOWN to SUCCESSFUL at k = 1, with an explicit induction proof: byte fetch-or, integer compare-exchange, and the unknown object-size query. Four false twins remain FAILED. All seven native ASan/UBSan runs agree; the false runs explicitly reach the error function. A defined harness takes three iterations, and sanitizer diagnostics are checked separately from the failure exit status.

The full labeled inventory contains 9,272 tests: 9,145 pass and 127 are declared skips (123 FUTURE, four KNOWNBUG). Two integration timeouts pass on isolated rerun: the native SC replay and progress flushing. The local verifier wrapper caps each verifier separately, preserving stricter CTest limits, and uses foreground timeout mode so the test harness can kill its process group. Native sanitizer programs remain uncapped.

## Benchmark outcome

With an 8 GiB address-space limit, the historical sample's baseline has fifteen 300-second timeouts and five allocation failures. After the change it has thirteen timeouts, six allocation failures, and one FAILED verdict agreeing with the expected-FALSE `gtco` task. There are no newly proved TRUE tasks in this sample. The `gtco` outcome is timing-sensitive: its historical-read sequence is identical in both logs and competing validation load differs, so the observed budget improvement is not attributed solely to the patch.

The first refusal in `uli526x` advances past its bit update to an unresolved call, and `scsi_tgt` advances past objectsize to `transfer_response`. These traces distinguish primitive coverage from a complete proof. Opaque calls retain their mandatory obligations. The original nightly's 16-GB setting was not reproduced because the brief mandates the stricter address-space cap for local runs.

The control sample has thirteen timeouts and seven allocation failures before, and eleven timeouts and nine allocation failures after. It produces no TRUE/FALSE verdict in either phase. No verdict in either sample contradicts its benchmark expectation. These limit outcomes and wall times are guides under shared CPU load, not causal performance measurements.

All 22 pinned guard mutations are caught, with zero unnoticed or invalid experiments. No category-wide benchmark sweep was run.

Follow-up issues: none
