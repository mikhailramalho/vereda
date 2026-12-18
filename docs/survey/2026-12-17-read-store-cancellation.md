# Exact read-over-write cancellation (not adopted)

Part of #2068. Not adopted: both dp83640 inputs still time out in their
first solve, the formula shrinks by under 1%, and the cilled walk gets
slower (0.97 s to 1.74 s). The code is not merged; this records the
formula profile and why cancelling direct store chains does not reach the
cost.

Measured against main ce445bb60932b91c5c50bf4ece0527959922b2f1.
The comparison uses incremental BMC, k-induction, LP64 and unreach-call for
both dp83640 inputs, with a 60-second wall limit and an 8-GiB address-space
limit. These are local replays of the options in contrib/benchexec, not
containerized BenchExec results. Peak memory is sampled process-tree RSS.

The initial formula profile identifies shared byte-memory and pointer-provenance
initialization histories. The cilled formula has 3,623 serialized stores and
644 selects; its largest byte and provenance definitions each contain 964
stores. The cpp formula has 5,888 stores and 5,697 selects; its largest
provenance definition contains 721 stores, with a 549-store byte definition.
These counts describe serialized SMT-LIB, rather than unique solver DAG nodes.
The cilled byte definition has 56 direct selects. The cpp byte/provenance roots
have 366 and 359 direct selects, respectively. Other reads are behind array
choices, so these are lower bounds on accesses to the shared histories.

Decoding the constant 96-bit indices and matching object numbers against global
allocation order identifies module parameter metadata, module descriptions,
author strings and source-name strings as substantial parts of those histories.
The 182-byte source-name string occurs in both, along with the 85-byte gpio
parameter description and 79-byte chosen-phy description. The histories also
contain live driver state. The same initialization histories are carried in
both byte and provenance arrays. Removing the whole histories would be wrong:
an address with unknown provenance can still alias them.

Terms::select now descends direct store chains before constructing a solver
select. It returns a stored value at an equal index and bypasses a write only
when equality is disproved. Index comparison recognizes constants, concatenated
components (including a packed constant against a concatenation), and a shared
symbolic base plus modular constant displacements. Unequal displacements of
the same width cannot name the same bit-vector value, including at wraparound.
A different concatenated component suffices to disprove equality; an unknown
component never suffices. Address decomposition is bounded and conservative.
Direct store descent is iterative, with a 256-store work budget. It stops at
the first possible alias or non-store array and does not expand array choices.
Constant-index/constant-store reads retain their existing budget rather than
spending an additional traversal budget. An unbounded prototype was rejected:
repeated independent reads can scan a large history quadratically, as the
interleaved two-object regression illustrates.

The solver equivalence test compares each rewritten read against a native
backend select, proving their disequality unsatisfiable. It covers modular
wraparound, constant and symbolic object components, packed addresses,
unknown-alias barriers, a folded 199-store symbolic chain, and an equivalent
residual read beyond the work budget in a 600-store chain. The existing
constant store-read boundary test remains unchanged. No new C test was added.

## Final dp83640 comparison

Timed runs use one verifier at a time, without IR or SMT dumps, with the
BenchExec semantic flags and a 60-second wall limit. All walks produce 32
checks. The solve times below are censored lower bounds, sampled from the
first solver-start line until termination every 50 ms. Both tasks expect
FAILED; neither revision obtains a verdict. Times vary with host load.

| Input | Revision | Walk seconds | Unfinished first solve seconds | RSS MiB | Verdict at 60 s |
| --- | --- | --- | --- | --- | --- |
| cilled | base | 0.973 | ~57.85 unfinished | 1706.4 | timeout |
| cilled | head | 1.741 | ~55.39 unfinished | 1675.6 | timeout |
| cpp | base | 26.866 | ~27.36 unfinished | 1270.1 | timeout |
| cpp | head | 28.562 | ~27.11 unfinished | 1252.4 | timeout |

Separate profiling runs serialize the first-bound formulas:

| Input | Revision | SMT-LIB bytes | Stores | Selects | Choices |
| --- | --- | --- | --- | --- | --- |
| cilled | base | 1,976,435 | 3,623 | 644 | 23,175 |
| cilled | head | 1,963,416 | 3,623 | 626 | 23,043 |
| cpp | base | 1,850,058 | 5,888 | 5,697 | 11,944 |
| cpp | head | 1,838,832 | 5,888 | 5,687 | 11,823 |

The change removes 18 serialized selects in cilled and 10 in cpp, together
with some choices. Total serialized store counts remain unchanged. This is a
small formula reduction, not a resolution of the dominant ambiguous-access
cost. Packed-constant comparison uses APInt components without creating terms.
Chain attribution above is structural, not a measurement of per-chain solver CPU.

## ReachSafety regression sample

Five evenly spaced tasks were selected from sorted eligible inputs in each of
Arrays, ControlFlow, Loops, Heap, BitVectors and Recursive. Each uses its YAML
data model and unreach-call, incremental BMC and k-induction. At most six
verifiers run concurrently. Both revisions give 15 SUCCESSFUL, 9 FAILED and 6
timeouts; all completed answers agree with task metadata. No verdict or timeout
regression was observed. Short-run RSS includes compiler sampling noise; these
local measurements cannot exclude small performance regressions.

| Input | Wall seconds main / change | RSS MiB main / change | Both results |
| --- | --- | --- | --- |
| array-cav19/array_doub_access_init_const.c | 1.398 / 1.372 | 231.9 / 231.6 | SUCCESSFUL |
| array-examples/standard_copy8_ground-1.i | 0.235 / 0.241 | 40.8 / 44.6 | SUCCESSFUL |
| array-fpi/ifeqn1f.c | 0.282 / 0.278 | 76.3 / 59.3 | FAILED |
| array-fpi/sina4.c | 60.045 / 60.053 | 1744.2 / 1744.9 | timeout |
| array-patterns/array2_pattern.c | 60.033 / 60.036 | 139.8 / 139.8 | timeout |
| infeasible-control-flow/conflict_branch1.c | 0.751 / 0.735 | 75.0 / 69.3 | SUCCESSFUL |
| locks/test_locks_14-1.c | 0.267 / 0.264 | 48.3 / 61.5 | SUCCESSFUL |
| longjmp/68-longjmp_07-returns_true.i | 0.222 / 0.217 | 44.2 / 42.6 | SUCCESSFUL |
| longjmp/68-longjmp_16-counting-local-one-method_unknown_1_neg.i | 0.212 / 0.211 | 41.8 / 44.0 | FAILED |
| memory-model/4SB.i | 60.048 / 60.047 | 608.7 / 620.4 | timeout |
| loop-acceleration/array_1-1.c | 0.210 / 0.266 | 40.7 / 45.1 | FAILED |
| loop-new/nested-1.i | 0.208 / 0.208 | 75.2 / 38.6 | SUCCESSFUL |
| loops-crafted-1/vnew2.c | 1.012 / 1.014 | 74.0 / 74.5 | SUCCESSFUL |
| nla-digbench-scaling/egcd3-ll_valuebound10.c | 60.022 / 60.010 | 591.4 / 597.0 | timeout |
| nla-digbench-scaling/knuth_valuebound10.i | 3.520 / 3.399 | 252.8 / 253.1 | SUCCESSFUL |
| firmware-common-simple/anonymous_struct_in_union.bug.c | 0.219 / 0.217 | 58.3 / 57.6 | FAILED |
| ldv-regression/alias_of_return_2.c_1.i | 0.216 / 0.215 | 37.8 / 41.1 | SUCCESSFUL |
| ldv-regression/stateful_check.c | 0.377 / 0.375 | 67.9 / 67.9 | FAILED |
| ldv-regression/test23-2.c | 0.279 / 0.278 | 59.4 / 58.7 | SUCCESSFUL |
| ldv-regression/volatile_alias.c_1.i | 0.219 / 0.222 | 50.0 / 31.8 | SUCCESSFUL |
| bitvector/byte_add-1.i | 0.278 / 0.272 | 76.2 / 76.2 | FAILED |
| bitvector/jain_2-1.c | 0.275 / 0.269 | 64.1 / 58.6 | SUCCESSFUL |
| bitvector/s3_clnt_2.BV.c.cil-2a.c | 0.914 / 0.892 | 86.1 / 86.8 | FAILED |
| bitvector/soft_float_2a.c.cil.c | 0.371 / 0.389 | 70.7 / 75.8 | SUCCESSFUL |
| bitvector-regression/implicitfloatconversion.c | 0.220 / 0.224 | 60.2 / 56.5 | FAILED |
| fuzzle-programs/01_fuzzle_30x30.c | 1.468 / 1.447 | 77.4 / 89.5 | FAILED |
| recursified_loop-simple/recursified_deep-nested.c | 60.040 / 60.032 | 449.6 / 450.0 | timeout |
| recursified_nla-digbench/recursified_ps4-ll.c | 60.005 / 60.031 | 1184.3 / 1184.3 | timeout |
| recursive-simple/fibo_15-1.c | 0.371 / 0.381 | 52.8 / 75.4 | SUCCESSFUL |
| recursive-simple/id2_i5_o5-2.c | 0.316 / 0.320 | 36.2 / 41.1 | SUCCESSFUL |

Three isolated paired repeats of knuth_valuebound10 had median wall times 2.559 / 2.571 seconds.

## Alias controls and validation

tests/vereda/object_partition_alias_safe.c: SUCCESSFUL before and after, wall 0.224 / 0.207 seconds and RSS 56.7 / 61.8 MiB.

tests/vereda/pointer_word_alias_fail.c: FAILED before and after, wall 0.259 / 0.258 seconds and RSS 77.7 / 77.7 MiB.

Both existing C controls were compiled with clang and ASan/UBSan. The safe
native control exits 0; the failing control reaches its explicit trap (exit
132). Leak detection was disabled because local ptrace restrictions prevent
LeakSanitizer from running. ASan and UBSan remain enabled. No new C fixture was
added; the new tests use C++ and a native solver-select equivalence oracle.

The final focused CTest run passes store_reads, source_invariants, read_store,
and mem_store_two_objects: 100% tests passed, 0 tests failed out of 4;
Total Test time (real) = 48.81 sec. The native-only sc_native test passed in
isolation (214.39 seconds). The final shards and a run of only unfinished shard-2 tests report:

Shard 1: exit 0, 3971 completed; {'Passed': 3899, 'Skipped': 72, 'Failed': 0, 'Timeout': 0}.

100% tests passed, 0 tests failed out of 3971
Total Test time (real) = 269.85 sec

Shard 2: exit -9, 3143 completed; {'Passed': 3113, 'Skipped': 30, 'Failed': 0, 'Timeout': 0}.

Outer limit prevented a CTest summary. Last completion: 3143/3971 Test #12816: vereda/struct_by_value_ptr .......................................   Passed    0.78 sec

Shard resume: exit 0, 828 completed; {'Passed': 785, 'Skipped': 43, 'Failed': 0, 'Timeout': 0}.

100% tests passed, 0 tests failed out of 828
Total Test time (real) =  49.45 sec

Combined: 7,797 passed, 145 skipped, no failures or test-level timeouts; all 7,942 selected tests are accounted for.

Follow-up issues: none (#2068 stays open for the ambiguous reads of the
shared initialization histories)
