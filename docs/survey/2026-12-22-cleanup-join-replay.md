# Replay scalar facts lost at heap joins for valid-memcleanup

## Profile

The cleanup subset in the gap profile contains 24 tasks across BER, FNV,
JEN, OAT, SAX and SFH. On 9399bb7f2 all six test10 violations and the
six positive and six negative test9 cases already agreed with the YAML.
The six remaining test3 cases completed k=1 and timed out in the k=3
base solve. Repeating on 0bfedf554 after #2436 landed gave the same
results.

On BER test3 the insertion loop exits at different counts, merging
a null list with several versions of a populated table. Following a
pointer through this join turns constant addresses into array lookups.
The base walk at k=3 took 0.096 s. With --dump-smt-too, the exact k=3
formula had 3,451 selects and 2,878 stores in 780 KiB, including the
unwinding checks. In a nine-second perf recording, CaDiCaL propagation
alone took 29.9% of 880 user-space samples.

Treating provenance tags separately from object IDs did not shrink the
dump. Coalescing repeated pointer choices and pruning contradicted
disjunction arms shrank it to 748 KiB but the solve stayed expensive.
Rebuilding the violation once per interval between ordered comparison
constants grew the dump to 2.2 MiB. I discarded those trials.

## Reuse the incoming facts

A join can lose an exact value of a nondeterministic integer input.
Collect values fixed by incoming equalities or singleton intervals
before the paths merge their memory. Restrict proposals to calls
outside loops in the entry activation. The integer range analysis
covers up to 64 bits. Repeated proposals are deduplicated within one
base state. This leaves the existing bound schedule alone.

When the resulting cleanup obligation has an array read, privately
walk the original program from entry with one proposed value at its
call site. Other input calls, uninitialised values and allocation
results keep their ordinary semantics. A private incremental state
retains the base's exact finite-loop folding. Without it, an inner
fixed computation in four of the hash families hit the bound before
the private walk reached the leak.

Only a replay that consumed the proposed call and eliminated the
array reads from its cleanup checks can go to the solver. A validated
violation is a real execution. Missing inputs, unsupported replay,
remaining reads and an inconclusive or clean result leave the original
symbolic walk and solver to decide. No candidate supplies a safety
proof. Correctness does not depend on the proposals being feasible or
exhaustive. The extra work on safe tasks depends on the number of
distinct incoming values. There is no timeout or numerical cutoff on
this search.

## Matched runs

Release builds using LLVM 23.1.6, the ILP32 property wrapper,
--incremental-bmc --k-induction and VEREDA_TRACE_QUERIES=1. Each task
had a 60-second wall limit, 6 GiB of virtual memory and two logical CPUs.
Five tasks could run concurrently. Times sum wall seconds across the
six hash families. Memory is the largest RSS in MiB.

| Group | Correct before → after | Seconds before → after | Peak before → after | Last complete k before → after |
|---|---:|---:|---:|---|
| test10-1 | 6 → 6 | 8.30 → 7.10 | 84 → 85 | 3 → 3 |
| nondeterministic test3-1 | 0 → 6 | 361.09 → 8.00 | 719 → 144 | 1 → 3 |
| test9-1 | 6 → 6 | 27.25 → 28.36 | 99 → 98 | 501 → 501 |
| test9-2 | 6 → 6 | 27.95 → 36.26 | 99 → 99 | 503 or 1001, unchanged |

There were six timeouts before and zero after. No wrong or UNKNOWN
verdicts occurred on either build. All six test3 violations used the
incoming count 2 and took 1.00–1.80 s each. JEN and SFH completed
test9-2 at 503. The others completed at 1001.

Two test9-2 cases took longer on the first pass. FNV and SAX took
8.61 and 8.51 seconds on the patch. Two more interleaved runs per
build on the same two CPUs took 4.51–4.61 seconds across all eight
runs. Neither test produced a replay proposal. No repeatable
slowdown was observed.

I checked the pending work for overlap. #2441 concerns root reachability,
#2442 addresses historical releases in memory safety and #2443 handles
overflow. The optimization in #2444 (8f46c6e55) requires unreach-call.

## Independent checks

Each task was compiled separately with GCC -m32 -O0 -fwrapv
-fno-builtin. A harness wrapped malloc and free with a live allocation
table and ran each binary under qemu-i386. An unknown free or allocation
failure aborted the run. Across all six families the live counts on
return were 1,004 for test10, 1,002 for test9-1, zero for test9-2, and
three for test3 at the replayed input 2. These executions check the
counterexamples and exercise the positive controls. They do not prove
the positive cases.

All 18 negative results reported FALSE_MEMCLEANUP and forgotten memory.
At this revision Vereda cannot write a violation witness for this
property. The six positive YAML witnesses on both builds were empty
invariant sets with matching property, ILP32 model and source SHA-256.

The new ILP32 and LP64 regressions check a fully freed list, a later
allocation whose failure leaks the list, and a leak requiring an
independent second input. Vereda refuted the allocation case with
ordinary malloc and proved it with --force-malloc-success at both
widths. A native run with count 2 and forced failure of the third
allocation left two live objects, versus zero on success. The symbolic
control required count 2 and a second input of 19. That native run
left one object live.

All six new test registrations passed. Of the 1,870 selected state,
probe, leak, cleanup and induction registrations, 1,859 passed and
11 skipped. The first run lacked the kinduction_incremental executable.
It passed after building the missing target and rerunning that test.

Follow-up issues: none.
