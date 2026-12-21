# Incremental exit leak queries

[Survey #2326](https://github.com/mikhailramalho/vereda/pull/2326)
found that the reachability ranks used by
[the original encoding](2026-12-03-memtrack-reachability.md) were
expensive across incremental bounds. Removing them everywhere also
made a single fixed OAT query at bound 105 take 24% longer. The
[diagnostic trials](https://github.com/mikhailramalho/vereda/blob/d7ae44489b842ce3679a041363efe5758c1cf5a0/docs/survey/2026-12-21-memtrack-closed-set.csv)
include both the gains and the regression.

## Scope and argument

Use the closed-set query only in Walk::finishLeaks for a deferred
incremental exit graph. Keep exact reachability by default, including
fixed unwinds even when the solver itself is incremental, callee
returns, induction goals, summaries and thread-ledger queries.

Fix program inputs, memory and the exit taken. The existing
[exit graph](2026-12-06-memtrack-exit-graph.md) includes its root,
edge and liveness predicates under disjoint guards. Suppose S contains
the root targets and is closed under edges from live members. Every
reachable object belongs to S by induction on path length. Thus a live
reportable object outside S certifies a leak. Conversely if there is
a leak, the reachable set itself is a valid S excluding that object.
A rootless cycle can be left out in full. If a root reaches the cycle,
closure forces every node along its live edges into S. Isolated objects
still use their root predicates directly.

The solver checks for a violation under a positive assumption or in
a disjunction. Each graph gets fresh membership Booleans local to
that query. At a checkpoint the walker saves the graph, exit guards
and earlier checks. On resume it restores those before building the
next query. No previous selection of S constrains the next bound.
An arbitrary satisfying S can include unreachable objects, so its
individual flags cannot be used to diagnose exact reachability.
The counterexample uses the violated claim and the original arrival
guard. The witness code never reads a membership flag as an object
address or a path choice.

## Paired measurements against 85f2a2aba

Two pairs per case in opposite orders. Each pair ran serially on a
single CPU of a shared host. Incremental tests used CPU 11 and fixed
tests CPU 10. Some trials overlapped regression tests on other CPUs.
Both RelWithDebInfo binaries used LLVM 23.1.6, camada 0.27, Bitwuzla
0.11.1, mimalloc 3.7.0 and the same library model bitcode. Use absolute
binary and Clang paths and SV-Benchmarks eb5dbd4c217.

```sh
taskset -c 11 perf stat -e instructions:u -- timeout -k 2 50 \
  ./vereda.py --bin "$binary" --clang "$clang" -m32 \
  --property-file "$sv/c/properties/valid-memsafety.prp" \
  "$sv/c/uthash-2.0.2/uthash_OAT_test7-1.i" \
  --incremental-bmc --max-k-step 61 --k-step 2
```

Substitute uthash_JEN_test7-1.i for JEN. Fixed runs replace the last
line with `--unwind 105` for OAT or `--unwind 115` for JEN.
[Trials](2026-12-21-incremental-exit-leaks.csv) label main as base
and this change as cut. The table gives independent medians, main →
change. Walk and solve sum Vereda's phase times over all bounds.
Wall includes the frontend and wrappers. Times are seconds and
instructions are billions retired in user mode.

| Mode | Walk | Solve | Total | Wall | Peak MB | Instructions |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Incremental OAT 61 | 0.263 → 0.203 | 13.534 → 5.796 | 13.841 → 6.048 | 14.167 → 6.348 | 220.5 → 102.5 | 20.976 → 10.401 |
| Incremental JEN 61 | 0.266 → 0.205 | 11.841 → 6.203 | 12.163 → 6.464 | 12.502 → 6.801 | 178 → 106 | 16.638 → 10.461 |
| Fixed OAT 105 | 0.230 → 0.232 | 0.750 → 0.755 | 1.026 → 1.032 | 1.348 → 1.390 | 85 → 86.5 | 2.277 → 2.278 |
| Fixed JEN 115 | 0.270 → 0.265 | 0.766 → 0.780 | 1.097 → 1.106 | 1.440 → 1.440 | 90.5 → 90.5 | 2.423 → 2.423 |

All four configurations returned UNKNOWN at the selected bound.
These figures measure the cost of exploring a prefix. Adding
`--dump-smt-only --dump-dir DIR` showed the OAT incremental formula
at bound 61 shrink from 144,153 to 112,955 bytes. All 62 membership
variables remain and all 62 ranks disappear. The OAT fixed formula at
bound 105 was byte-identical at 251,227 bytes with 106 ranks.

On ldv-memsafety/memleaks_test13.i (ldv, default incremental options,
k=0 in the CSV), both programs returned TRUE. Both _1 and _2 variants
gave FALSE_MEMTRACK in every trial. Instruction counts changed by
less than 1% on each control.

## Regression checks

All 218 tests selected by `ctest --test-dir build -R "^vereda/.*memtrack" -j8`
passed with the library models built. The new cycle stays reachable
on all exits in the safe case. In the failing twin, both binaries show
i = 1 and root = NULL on the second iteration under both pointer widths
in fixed and incremental runs. Separate SMT checks cover deferred exits,
fixed BMC with an incremental solver, and exact callee returns.

Follow-up issues: none
