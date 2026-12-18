# Advancing the reachable prefix at historical reads

For #2170 I matched the unreach-call YAML names in the uthash-2.0.2
BenchExec XML from the [December 17 run](https://github.com/mikhailramalho/vereda/actions/runs/49973052952)
and the [December 18 run](https://github.com/mikhailramalho/vereda/actions/runs/50214903196).
Of 192 tasks, 36 went from a correct result to a timeout. The example
`uthash_BER_test1-1.i` in the issue is a separate timing control.

A covered historical load may introduce an independent value even when
the concrete prefix has no old objects. The reachable walk can finish
before the solver has to consider combinations of these values. On the
first sequential step walk, each distinct covered load site with a
possible historical arm gives the base one configured k-step. Repeated
executions of that instruction share the opportunity. Fold and retry
callbacks keep their existing bound progression. Neither the query size
nor elapsed time selects an order.

This applies only when the base has a checkpoint and either all open cuts
have finite bounds or the checkpoint's header test continued under exactly
its incoming guard. Finite bounds alone missed counted loops whose index
is taken by address. Yielding unconditionally made several driver cases
time out when a symbolic exit forced a much harder base solve. The guard
comparison is a scheduling hint. It never discharges an unwinding check.

The driver keeps the entire arbitrary-state walk suspended. Unless the
base returns a terminal result, the step resumes with the same historical
value domain, candidates and checks. A configured final bound, parallel
step worker, witness replay or SMT dump cannot start a new yield.

## Measurements

Release build with LLVM 23.1.6, SV-Benchmarks `eb5dbd4c217`, ILP32
uthash and LP64 Linux drivers, incremental BMC and k-induction. Times
below are Vereda totals on a shared host. Each benchmark had an 8 GiB
address space limit. The 60-second wall limit included compilation.

On main at `0d4c83cf1`, the BER timing control took 19.535 seconds.
The changed build took 0.075 seconds and finished at bound 11. The
BER test2-1, test6-1 and test8-1 controls timed out on main.

Of the 36 regressions, 35 now return TRUE by complete unwinding at
bound 11 in 0.052–0.154 seconds. The remaining
`uthash_JEN_nondet_test1-2.i` reached the same final base query and
timed out there. It returned TRUE in 72.870 seconds with a 180-second
allowance. The December 17 nightly spent 36.521 seconds solving that
base query. None of the 36 needed a speculative step solve on this build.

For the [historical driver gains](2026-12-17-historical-heap-links.md)
I replayed all 33 matching files at maximum bound one. All 32 gains
still returned TRUE. With an explicit maximum of 384 and step of two
all 32 also succeeded. The extra matching xenfs `ldv_main1` input was
UNKNOWN at one on both builds and timed out with the higher limit on
the changed build. The ordinary property-file defaults supply unlimited
steps and can discharge some of these inputs by reachability analysis
before invoking induction.

The regression pair reads three fields through a predecessor link and
forces the base to reach the last iteration before the first step solve.
Both pointer widths also passed native ASan and UBSan replay with leak
detection disabled, exiting with zero or reaching the error hook with
exit code 42. A symbolic loop exit in the historical-read control still
gets its induction proof without advancing the base at a load.
