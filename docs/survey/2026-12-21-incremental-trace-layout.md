# Observe layout dependencies once per retained trace entry

The December 21 nightly (50742727598) timed out on the termination task
`loops/nec11.c`. On main `2d7392d81`, a six-second user-mode cycle profile
at 197 Hz attributed 57% of samples to `Terms::observeLayout`, 16% to set
insertion and 14% to `BMCState::observeOutputs`. At each bound the driver
revisited every step in the retained counterexample trace. Even when the
term cache hits, extending a trace by a constant number of steps per
bound makes the total number of root visits quadratic.

The trace and its Terms live together in the retained BMC state. A step
and a summary keep their original terms until removed. Give each sequence
a cursor, advance it after observation, and rewind it at truncation so
even a replacement of equal length gets checked. The memory stage
registers each fresh base before it can reach the trace. Once layout
constraints are published there is no more observation to do. Continue
scanning mutable checks, header arrivals and lasso candidates every time.

## Measurements

Release build, LLVM 23.1.6, camada 0.27, CPUs 20–29. Times in seconds
include the front end. Three pairs per row in AB, BA, AB order, reporting
medians, except the 40,000-iteration runs which used one pair each.
These ran alongside other tests, so small differences are noise.

| Reachability, ILP32 | Bounds checked | Main | Patch | Outcome |
| --- | ---: | ---: | ---: | --- |
| Safe, 12,000 iterations | 6,001 | 5.22 | 0.91 | TRUE |
| Late failure, 12,000 iterations | 6,001 | 5.23 | 0.91 | FALSE_REACH |
| Safe, 40,000 iterations | 20,001 | 56.52 | 2.92 | TRUE |
| Late failure, 40,000 iterations | 19,518 / 20,001 | 60 s timeout | 2.94 | timeout / FALSE_REACH |

These synthetic controls preserve a symbolic entry guard and use a
full-period recurrence modulo 65536. Run `./vereda -m32 --property
unreach-call --k-step 2 --max-k-step 12001 case.c`. For 40,000 iterations
use 27584 as the target and 40001 as the maximum bound. For the failing
twin change the last comparison to `x == 4`.

```c
extern _Bool __VERIFIER_nondet_bool(void);
extern void reach_error(void);
int main(void) {
  _Bool run = __VERIFIER_nondet_bool();
  int i = 0, x = 0;
  while (run) {
    if (x == 4) x = 0;
    x++;
    if ((i = (i * 5 + 1) & 65535) == 34080) {
      if (x == 3) reach_error();
      break;
    }
  }
}
```

SV-Benchmarks used `./vereda-wrapper.py -m32 --incremental-bmc
--k-induction --property-file .../termination.prp`. For the open-ended
cases set `--max-k-step` as shown to compare the same amount of work.
The wrapper uses a step of one with that flag and two otherwise.

| Termination task | Maximum k | Main | Patch | Outcome |
| --- | ---: | ---: | ---: | --- |
| loops/nec11.c | 10001 | 8.12 | 1.61 | UNKNOWN |
| loop-acceleration/phases_2-1.c | 10001 | 7.12 | 1.91 | UNKNOWN |
| seq-mthreaded/pals_opt-floodmax.3.1.ufo.UNBOUNDED.pals.c | 2001 | 8.72 | 4.52 | UNKNOWN |
| recursified_loop-crafted/recursified_simple_array_index_value_3.i | unlimited | 1.01 | 0.91 | TRUE |
| loop-acceleration/array_4.i | unlimited | 5.71 | 5.31 | TRUE |
| termination-nla/cohencu7-both-t.c | unlimited | 10.52 | 10.42 | TRUE |

The fixed-bound runs measure throughput. They do not establish a new
SV-COMP verdict. Two other unlimited controls, the termination task
`pals_lcr.6_overflow.ufo.UNBOUNDED.pals.c` and the reachability task
`loop-new/gauss_sum.i`, reached the external 80-second cutoff on both
builds in the first pair.

Follow-up issues: none
