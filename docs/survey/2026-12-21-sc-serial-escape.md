# Probe one SC schedule for shared pointer escapes

The snapshot encoding in #2344 removes the memory exhaustion on the
work-stealing queues. In a 58 s user-cycle sample per queue with
`perf record -e cycles:u -F 147`, CaDiCaL propagation took 19% on both
queues and clause elimination sorting and resolution together took 15%.
The first shared pointer admission query still exceeded that entire run.

## One restricted SAT query

A single schedule with an invalid pointer is enough to refuse admission.
Try main up to its first join, then each worker in thread order, then the
rest of main. Fix the foreign-step gaps to those counts in the usual
clock encoding. Keep the same slots, program order, atomic exclusions,
synchronization reads and lifecycle edges. Enforce strict clock order
across segment boundaries. Keep the whole join instruction in the suffix.

For shared memory, combine consecutive bytes of the same instruction
only when they have the same guard and kind and provably consecutive
addresses. Require naturally aligned power-of-two transfers when enabled.
An equal-size preceding write then either covers the whole read or misses
it. For different sizes, two aligned ranges intersect exactly when the
bases agree above the offset bits of the larger transfer. Exclude those
intersections in the probe. Each read observes the last enabled matching
write before its clock or its initial value. The comparison includes
every provenance bit. An RMW observes before writing.

A SAT answer to the disjunction of invalid pointer conditions therefore
exhibits an escape under the usual SC rules. It produces the same
unsupported result as the existing admission check. Roll back the
temporary constraints on every exit. A miss, inapplicable transfer or
solver timeout leaves all admission obligations for the ordinary full
schedule search. Only try this for symbolic ledgers above the existing
65,536 byte pair threshold when packed transfers fit that budget. A miss
costs the extra encoding and up to a 15 s solver budget, subject to solver
interrupt latency.

## Measurements

Use #2344 at `f899ae119` merged with main `dd331aac2` on both sides.
Build Release with Clang and LLVM 23.1.6 including the C models. Save the
frontend IR for SV-Benchmarks `pthread-complex/workstealqueue_mutex-{1,2}.c`
once per target. Use the default LP64 checks and the ILP32
`--property no-data-race` checks. Run the changed binary then the baseline
on the same CPU for each input, with the two queues on separate CPUs.

```sh
VEREDA_TRACE_QUERIES=1 taskset -c "$CPU" prlimit --as=3500000000 \
  /usr/bin/time -f '%e %M' timeout 58 "$BIN" --max-k-step 4 "$@" "$BC"
```

| Input | Baseline wall s | New wall s | New admission s | Baseline RSS KiB | New RSS KiB |
|---|---:|---:|---:|---:|---:|
| LP64 queue 1 | timeout | 11.91 | 7.86 | 1370544 | 732528 |
| LP64 queue 2 | timeout | 11.51 | 7.39 | 1373460 | 737200 |
| ILP32 queue 1 | timeout | 11.41 | 9.80 | 923524 | 579864 |
| ILP32 queue 2 | timeout | 5.81 | 4.27 | 925464 | 415396 |

With `VEREDA_TRACE_QUERIES=1`, both LP64 runs finished the preceding
mutex audit in 2.81–2.87 s. The baseline timed out in query 34 on LP64
and 265 on ILP32. The probe found an invalid shared pointer escape in
each run. The result is UNKNOWN on all four inputs. This saves time
diagnosing the unsupported case and does not establish a property verdict.

Both builds agreed on the safe and false twins for shared heap pointers,
CAS pointers, pointer aliases, private pointer aliases and prefix pointer
bytes at both widths. Each returned 10 SUCCESSFUL and 10 FAILED.

## Assertion order on ordinary schedules

[The first CI benchmark](https://github.com/mikhailramalho/vereda/actions/runs/50894376775/job/157111047901)
measured `vereda/thread_heap_reuse_decode` at 0.18 s on base and 1.20 s
on the PR. Its source and header were identical across branches. The
benchmark compares property paths after expanding `%S`, so different
checkout directories explain the fixture note. Using a single fixture
for both binaries also reproduced the slowdown locally.

Moving SC linking after the heap constraints changed SAT search even on
a small ledger with no serial query. Decide eligibility immediately
after collecting mutex sections. Preserve the previous assertion order
unless the ledger can run a serial probe.

With `tests/bench.py --list` and the same fixture on both sides, main
`4a847bcdf` took 0.42 s and the merged PR took 2.75 s before this change
(0.13 s and 2.47 s solving). The paired rerun after this change took
0.69 s on main and 0.61 s on the PR (0.20 s and 0.18 s solving). The
machine was busier on the second pair. All twelve heap reuse cases at
the two target widths kept their verdicts and passed the benchmark.

Follow-up issues: none
