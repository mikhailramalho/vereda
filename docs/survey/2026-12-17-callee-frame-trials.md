# How much does a frame trial spend in callee loops?

At 63472c774 the maximum backedge check applies separately to each
inner loop. A frame trial can therefore visit the product of the trip
counts. For #2051 I measured how often that happens and what the walk
gains when the proof succeeds.

## Controlled nests

Starting from `summary_frame_nested_safe`, keep the 12-element caller,
set the callee's `j` loop to 12 trips and wrap it in zero to three
more 12-trip loops with independent unsigned counters. At depth d the
expected values at indices 10 and 11 are 10 and 18 plus 66 times
12^(d−1), respectively. For a refused twin, read `p[(i+1)%12]` in
place of `p[i]` and check only index 10. It reads the still-zero
element 11, but reads across iterations prevent a frame proof.

Temporary instrumentation in `provesFrame` timed `trial.region` through
`trial.drive` with a steady clock and counted the recorded accesses.
This excludes the subsequent alias proof and replay. Each case ran
three times at 64 bits with `--unwind 13`. All proved the assertion.
Each accepted run reported one summary and each refused run reported
none. Times are medians in milliseconds. The last two columns are
separate uninstrumented runs of the accepted case using the default
and `--no-summarize-array-loops` respectively.

| Depth | Accesses per trial | Accepted trial | Refused trial | Default walk | Walk without summaries |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 14 | 0.73 | 0.86 | 3 | 6 |
| 2 | 146 | 4.48 | 11.09 | 10 | 37 |
| 3 | 1,730 | 46.16 | 113.41 | 97 | 301 |
| 4 | 20,738 | 565.58 | 1,014.30 | 1,203 | 3,861 |

Both trials record 12^d reads and two writes. A refusal spends that
work before unrolling. The depth-four refused twin took 5,798 ms for
the complete instrumented walk. Timing varied under load, with the
refused trial alone ranging from 709 to 1,428 ms. The two programs
also compute different addresses, so the difference between their
trial times cannot be attributed to refusal.

## Benchmark exposure

I screened 530 SV-Benchmarks tasks at eb5dbd4c217 from C families
matching `array-*`, `loop*`, `bitvector*` and `verifythis`. Selection
required unreach-call metadata and at least two textual occurrences
of `for` or `while` followed by optional whitespace and an opening
parenthesis in the named C or preprocessed input. This includes
sequential loops. I used the declared data model and unreach-call
property with `--unwind 257` to admit loops through the existing
256-backedge limit. Each run had three seconds and 4 GiB of address
space. This measures exposure during bounded exploration. In
particular, 249 runs reached the time limit, and later trials in
those programs could be missed.

Across 224 tasks the probe logged 1,066 completed frame trials.
An entry marker before the walk recorded **zero** trials with a
nonempty `nestedCallees` list, including in the timed-out runs.
Thus the controlled nests demonstrate real work, but this sample
provides no evidence that refusing deep nests would help. The
accepted depth-four case would lose a substantial saving. Keep
the existing per-loop bound and frame proof unchanged.

Follow-up issues: #2051
