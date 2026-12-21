# Stack range bounds and resumed historical steps

The benchmark on #2301 compared 8fbc5ab9f with 35f4c216b. The
measurements here compare matching Release builds of 3ccdf8fd9 and
the branch merged with that main at 2c9e7d309. They use LLVM 23.1.6,
Bitwuzla, mimalloc, CPUs 10–19, and tests/bench.py with three jobs.
Each comparison runs the binaries side by side. Times are wall seconds.

| Test | Main | Merged | Main on rerun | Revised |
| --- | ---: | ---: | ---: | ---: |
| esbmc-csmith/csmith04 | 2.57 | 11.02 | 2.17 | 3.60 |
| vereda/data_race_bytes_mutexsel_safe@run2 | 7.14 | 15.69 | 5.87 | 5.97 |
| vereda/kinduction_points_to_prefix_site_false@run2 | 0.41 | 4.10 | 0.27 | 0.43 |
| esbmc/32_floppy | 57.08 | 38.62 | 55.23 | 44.16 |

The merged build reproduced three regressions. The floppy slowdown
from the older comparison did not reproduce on this main. The revised
build passed all four comparisons. Csmith still used more memory
(296 vs 174 MB) and time. Every verdict matched.

## Layout

Restore the checked endpoint sum for ordinary allocations. For a
hidden reusable stack object of fixed size, the solver can constrain
its independent base directly to at most the top of the usable region
minus the size. Check the size first to rule out subtraction underflow.
This preserves the same set of valid ranges. The memory test covers
the last allowed base, a one-byte excess, wrap and a missing allocation
on both data models.

Using endpoint sums everywhere restored the mutex comparison but
cost 69.86 seconds against 54.28 on floppy. Csmith took 4.88 against
2.42. Its SAT model initially violated 697 of 9486 deferred pairs.
The floppy model satisfied every checked pair on the first try.
Including reusable stack objects in the retractable chain alone left
both regressions. Keep the existing layout and validation rules.
The measured difference depends on solver search and the arithmetic
encoding, with no general guarantee about solve time.

## Historical step

The prefix-site case reached a second arbitrary-state solver query
taking about three seconds. Its reachable checks had all folded away
apart from the unwinding cut. Before resuming a historical step in
this situation, try one more configured base bound, once per depth.
A terminal base verdict is authoritative. An open bound leaves the
ordinary induction obligations in place. The existing bound check,
worker separation and dump restrictions still apply.

On both widths, a maximum of two remained UNKNOWN. A maximum of four
gave a reachable failure at bound three before resuming the step.
The regression checks this order and the verdict.

Follow-up issues: #2262
