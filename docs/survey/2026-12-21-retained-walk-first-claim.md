# Check the first claim on a solver retained from the walk

The default solver usually gets the disjunction of the current phase.
A SAT answer may then need another solve to identify the earliest failure.
A symbolic memory operation can already have asked an assumption query
during the walk. When that query's state is retained, the backend has
already entered incremental mode. It can try the first pending claim
without asserting all the later claims.

For 32_floppy on 030a2adbe, a trace with VEREDA_TRACE_QUERIES=1 showed
58.70 s in the backend for the disjunction and 71.65 s for the earlier
slice. Both models passed validation of all 217 deferred stack pairs.
Validation itself took 0.62 s combined. The counterexample violates the
first pending claim. A separate diagnostic counted 198 distinct groups.

## Decision and scope

In decideNonIncremental, when the solver retains a walk query and at
least two groups remain, try the first pending safety group as an
assumption. All global constraints remain in force and the regular
solver validates deferred separations. A SAT answer supplies the
counterexample through the existing model and witness path. A first
group violation implies the full disjunction and has no earlier pending
group to search. On UNSAT or an inconclusive answer the original ordered
phase still runs, including the first claim. This costs an extra query
if the first claim holds. A solver abort or allocation error still
propagates through the usual error handling.

The optimization leaves fresh solvers, multi-property mode, unwinding
queries, deferred free order and the incremental decision path alone.
The solver verdict unit checks the assumption, first failure, an excluded
first claim, an inconclusive probe, forced renewal and all-check mode.

## Measurements

The commands match the three workloads in PR #2322. I ran one verifier
at a time pinned to CPU 35 and reversed the build order each round.
The shared host also ran builds and tests on other CPUs. Each binary used
its own vereda.py with an explicit --bin and --clang, LLVM 23.1.6,
camada 0.27, Bitwuzla 0.11.1, mimalloc 3.7.0 and RelWithDebInfo.
The two C cases used default checks. The array case used sv-benchmarks
eb5dbd4c21732c7a6bea1d66a81ac32d29cc8c26, unreach-call.prp, -m32
and --incremental-bmc. The reported total excludes the front end.
I summed walk and solve lines across bounds. The table gives medians in
seconds, total ranges, peak memory and retired user instructions from
perf stat for the whole command including the front end.

The [first comparison](2026-12-21-retained-walk-first-claim/triplets.csv)
uses the original cbb9ed60d, the initial main 030a2adbe and this change
8337bda9b. There are four rounds for the shorter cases and two for
floppy. Each revision uses its own build directory.

| Case | Revision | Walk | Solve | Total [min–max] | MB | Billion instructions |
| --- | --- | ---: | ---: | --- | ---: | ---: |
| floppy | cbb9ed60 | 27.024 | 90.395 | 117.573 [109.508–125.638] | 1860.5 | 437.082 |
| floppy | 030a2adb | 12.212 | 122.489 | 134.859 [124.748–144.970] | 1316 | 462.384 |
| floppy | 8337bda9 | 11.304 | 47.609 | 59.069 [58.559–59.579] | 1260.5 | 235.848 |
| framebuffer | cbb9ed60 | 0.679 | 1.226 | 1.939 [1.923–1.943] | 203 | 7.928 |
| framebuffer | 030a2adb | 0.583 | 2.491 | 3.105 [3.034–3.182] | 373.5 | 11.868 |
| framebuffer | 8337bda9 | 0.599 | 2.513 | 3.145 [3.091–3.191] | 373 | 11.860 |
| array | cbb9ed60 | 0.489 | 4.493 | 5.024 [4.740–5.192] | 73 | 19.277 |
| array | 030a2adb | 0.438 | 4.481 | 5.010 [4.722–5.037] | 74.5 | 19.164 |
| array | 8337bda9 | 0.424 | 4.537 | 5.067 [4.740–5.097] | 75 | 19.165 |

Floppy's median total fell by 56% relative to main and 50% relative to
the original build. Its two totals are close despite the spread in the
baselines. The hot query during the walk remains in place. Almost all
the savings came from final solving. On framebuffer and array, the
medians differ by about 1% from main and the instruction counts by
less than 0.1%. This change leaves the separate framebuffer regression
in place.

### Recheck after #2302 and #2305

The [second comparison](2026-12-21-retained-walk-first-claim/pairs.csv)
pairs main 85f2a2aba with this change merged onto that tip (c34455ca).
I ran the first two rounds for each case, then added two more rounds
for each shorter case.

| Case | Revision | Walk | Solve | Total [min–max] | MB | Billion instructions |
| --- | --- | ---: | ---: | --- | ---: | ---: |
| floppy | 85f2a2ab | 11.979 | 124.993 | 137.129 [128.568–145.690] | 1263.5 | 462.411 |
| floppy | c34455ca | 12.559 | 49.800 | 62.530 [59.992–65.067] | 1261.5 | 235.922 |
| framebuffer | 85f2a2ab | 0.609 | 2.548 | 3.190 [2.962–3.508] | 372 | 11.867 |
| framebuffer | c34455ca | 0.605 | 2.551 | 3.190 [2.926–3.532] | 372 | 11.874 |
| array | 85f2a2ab | 0.415 | 4.677 | 5.173 [4.579–5.544] | 74 | 19.170 |
| array | c34455ca | 0.418 | 4.634 | 5.126 [4.616–5.667] | 74 | 19.162 |

Floppy was faster in both orders. Total time fell by 54% at the median
and user instructions by 49%. There are only two long runs per build,
so the exact wall-time benefit is uncertain. The two shorter cases
showed overlapping total ranges with similar instruction counts. In a
separate integration check I also linked the framebuffer change from
e0cec3a84 on top of c34455ca. Floppy still failed at line 2155 in
57.893 s with 235.851 billion instructions.

## Reproduction and checks

Use separate Ninja builds with the dependencies above. Set BIN to each
build's absolute vereda path, CLANG to the matching compiler and SV to
the sv-benchmarks/c directory. From that build directory run the
following for each input, alternating revision order before moving on
to the next input.

```sh
taskset -c 35 perf stat -e instructions:u -- ../vereda.py --bin "$BIN" --clang "$CLANG" \
    ../tests/esbmc-unix2/27_exStbFb.c
taskset -c 35 perf stat -e instructions:u -- python3 ../vereda.py --bin "$BIN" --clang "$CLANG" \
    --property-file "$SV/properties/unreach-call.prp" -m32 --incremental-bmc \
    "$SV/loop-acceleration/array_4.i"
taskset -c 35 perf stat -e instructions:u -- ../vereda.py --bin "$BIN" --clang "$CLANG" \
    ../tests/esbmc/32_floppy.c
```

The C cases still fail at lines 4218 (array bounds) and 2155 (null
pointer), respectively. The array proof still succeeds. On each build
of this change, 502 of 504 targeted Vereda tests passed. The two
existing KNOWNBUG modes of layout_onepast_deref_loaded_fail skipped.
A second selection of imported C tests plus the two solver units had
266 passes and 104 skips. Both selections included memory operations,
layout and solver checks and had no failures.
