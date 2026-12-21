# Learning incremental claims at symbolic joins

[The earlier survey](https://github.com/mikhailramalho/vereda/pull/2325)
found that learning every ordinary UNSAT result helped some loops and
slowed others. I reran the diagnostic at `dd331aac2`, after #2328.
On `odd.c` and `bin-suffix-5.c` constant projection eliminated the relevant
claims. Both the baseline and blanket learning took about 1.22 billion
instructions at maximum bound 256. On `sum01-2.i`, blanket learning
still increased instructions from 1.408 to 1.506 billion at 128.

## Which proofs to retain

At later bounds an exit value can be a larger choice containing the same
symbolic expressions. Try learning an ordinary UNSAT claim when its guard
is a disjunction and its failed test uses a bitvector choice with a
symbolic arm. Inspect at most 32 terms of the failed test, skipping
choice selectors. Skip comparisons between two nonconstant bitvectors.
The budget limits inspection cost. A missed opportunity leaves the old
solver query unchanged. Neither the source location nor the loop bound
enters the decision.

I initially allowed comparisons between two changing values. On
`linear-inequality-inv-a.c` this saved 25% of instructions at bound
64 but increased instructions from 35.50 to 38.79 billion and peak RSS
from 111 to 141 MiB when proving the task at 257. Restricting the search
avoids retaining that growing relation. This is a performance heuristic.
Even a selected proof may never be reused.

The ordinary check asks about the whole conjunction. If UNSAT, current
constraints entail its negation. Assert exactly that negation at the
same solver level. The postcondition alone may still fail outside the
guard. Pop discards the consequence with the premises. Renewal replays
only the recorded constraints, excluding these solver-local lemmas.
Skip learning under retractable chain order. The layout solver already
retries a failed speculative order without that order before returning
UNSAT. SAT and UNKNOWN, unwinding queries, and nonincremental claims
do not enter the new path. Split claims keep their own lemma rule.

## Measurements

Release main at `6de852621` (including #2342) and the change, in order
main/change/change/main per input. Each side shows the mean of two runs
on the same CPU. Groups ran concurrently on CPUs 30–33 on a shared host.
Wall time, user instructions and maximum RSS include the front end. The
verifier reports its own total. The command was
`./vereda --bin <binary> --clang <clang-23> --entry main --property unreach-call
-m32 --incremental-bmc --max-k-step K --k-step 2 <input>` with a 35 s
timeout. Inputs under SV-Benchmarks come from `loops`, `loop-invariants`
and `loop-acceleration`.

| Input | K | Wall (s) | Verifier (s) | Instructions (billions) | Peak RSS (MiB) | Verdict |
| --- | ---: | ---: | ---: | ---: | ---: | --- |
| terminator_03-2.i | 128 | 1.75 → 1.45 | 1.554 → 1.268 | 6.576 → 4.698 | 109.1 → 98.9 | UNKNOWN |
| trex03-2.c | 64 | 1.40 → 1.16 | 1.245 → 0.994 | 5.755 → 4.040 | 83.4 → 81.4 | UNKNOWN |
| terminator_02-2.c | 96 | 1.80 → 1.50 | 1.615 → 1.306 | 7.128 → 5.394 | 99.0 → 89.0 | UNKNOWN |
| trex02-1.c | 96 | 0.80 → 0.60 | 0.593 → 0.452 | 2.709 → 1.914 | 57.1 → 53.1 | UNKNOWN |
| sum01-2.i | 128 | 0.50 → 0.50 | 0.342 → 0.345 | 1.357 → 1.353 | 49.2 → 48.7 | UNKNOWN |
| odd.c | 256 | 0.50 → 0.50 | 0.266 → 0.268 | 1.219 → 1.218 | 49.7 → 50.0 | UNKNOWN |
| bin-suffix-5.c | 256 | 0.50 → 0.50 | 0.265 → 0.267 | 1.217 → 1.218 | 49.8 → 50.0 | UNKNOWN |
| linear_search.c | 64 | 0.25 → 0.45 | 0.072 → 0.145 | 0.378 → 0.378 | 48.5 → 48.5 | FAILED |
| diamond_1-1.c | 64 | 0.20 → 0.20 | 0.020 → 0.019 | 0.246 → 0.246 | 46.9 → 47.2 | UNKNOWN |
| array_4.i | 1025 | 5.41 → 5.36 | 5.235 → 5.170 | 19.080 → 19.082 | 77.0 → 75.8 | SUCCESSFUL |
| terminator_03-2.i, finite | 128 | 2.10 → 1.90 | 1.938 → 1.715 | 8.193 → 6.447 | 104.8 → 99.2 | SUCCESSFUL |
| trex02-1.c, finite | 96 | 1.00 → 0.90 | 0.814 → 0.686 | 4.006 → 3.169 | 59.9 → 56.1 | SUCCESSFUL |
| diamond_1-1.c | 128 | 0.20 → 0.20 | 0.025 → 0.025 | 0.254 → 0.254 | 47.2 → 46.9 | SUCCESSFUL |
| sum01_bug02.i | 128 | 0.20 → 0.20 | 0.014 → 0.015 | 0.240 → 0.240 | 48.1 → 47.9 | FAILED |
| sum_array-2-2.i | 64 | 0.40 → 0.40 | 0.215 → 0.218 | 0.996 → 0.999 | 66.8 → 66.6 | UNKNOWN |
| linear-inequality-inv-a.c | 64 | 0.80 → 0.80 | 0.613 → 0.614 | 2.845 → 2.845 | 60.3 → 60.0 | UNKNOWN |
| linear-inequality-inv-c.c | 64 | 0.80 → 0.80 | 0.595 → 0.601 | 2.761 → 2.762 | 64.4 → 64.6 | UNKNOWN |
| linear_sea.ch.c | 64 | 0.30 → 0.30 | 0.138 → 0.139 | 0.686 → 0.686 | 48.5 → 48.5 | UNKNOWN |
| veris.c_NetBSD-libc_loop.i | 64 | 0.20 → 0.20 | 0.015 → 0.014 | 0.245 → 0.245 | 47.9 → 48.1 | SUCCESSFUL |
| verisec_NetBSD-libc_loop.i | 64 | 0.20 → 0.20 | 0.016 → 0.016 | 0.245 → 0.245 | 48.5 → 48.5 | FAILED |
| vogal-1.i | 64 | 0.20 → 0.20 | 0.016 → 0.016 | 0.245 → 0.245 | 48.9 → 49.1 | SUCCESSFUL |
| diamond_2-2.c | 64 | 0.20 → 0.20 | 0.013 → 0.014 | 0.237 → 0.237 | 47.8 → 47.8 | SUCCESSFUL |
| trex03-2.c, finite | 64 | 16.52 → 10.76 | 16.362 → 10.575 | 68.922 → 44.596 | 80.7 → 72.7 | SUCCESSFUL |
| terminator_02-2.c, finite | 96 | 1.10 → 0.90 | 0.962 → 0.758 | 4.458 → 3.398 | 57.7 → 56.4 | SUCCESSFUL |
| linear-inequality-inv-a.c | 257 | 9.21 → 9.16 | 9.024 → 8.962 | 35.497 → 35.496 | 114.5 → 112.3 | SUCCESSFUL |

The first four prefixes still end UNKNOWN. With k-induction, all seven
original gain and regression inputs already proved successful on both
builds in under 40 ms of verifier time. The gain applies to incremental
BMC. Wall times vary with host load. On `linear_search.c` the
two builds used the same instruction count. Four more alternating runs
per build gave 0.20 s wall each time and 54–56 ms of verifier time.

To measure completed proofs, the finite rows add an early return before
the loop in each input. The return conditions are `x < -24` for
`terminator_03-2.i`, `x > 94` for `trex02-1.c`,
`x1 > 8 || x2 > 8 || x3 > 8` for `trex03-2.c` and
`x < 90 || z > 105` for `terminator_02-2.c`. The first condition
precedes the existing check on y. Larger finite variants with 20 in
place of 8 and 30/112 in place of 90/105 hit 35 seconds on both main
and an earlier symbolic-join prototype at `dd331aac2`. The table uses
the smaller domains that could finish.

The 116 inputs from #2325's screen were also run to maximum bound 64
with an eight-second timeout. The two builds agreed on 35 successes,
40 failures, 39 unknowns and the two timeouts
(`loops/insertion_sort-2-2.c` and `loops/n.c24.i`).

Follow-up issues: none
