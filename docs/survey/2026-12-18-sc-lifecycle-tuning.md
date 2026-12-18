# Keep local overwrites on the existing SC path

The first lifecycle pruning experiment in the [order survey](2026-12-18-sc-lifecycle-order.md)
made five of the six mix tasks slower. Compare the source bounds in
the dumps for f122ec577 and 392c4d505. All 126 removed bounds concerned
a reader's own stores. Each affected read lost just one or two bounds.
The existing laterLocal condition already prevented those writes from
supplying the read. Removing the corresponding clauses disturbed solver
search without capturing extra cross-thread order for these tasks.

Retain that local encoding and the ordinary clock comparisons for
surviving writes. Keep the new elimination of future writes, older
foreign writes and writes overwritten across thread boundaries. The
pre-create and post-join control still drops from 16 source lower
bounds to one. All six pthread-wmm mix queries now have byte-identical
SMT commands to f122ec577.

Repeat the same paired setup, reversing order on the second pass. Host
load changed between experiments, so compare only within each pair.
All 24 runs produced FALSE_REACH. Times below are wall seconds.

| Input | Baseline | Final |
|---|---:|---:|
| mix001.oepc | 22.837 / 20.132 | 20.533 / 22.137 |
| mix001.opt | 17.93 / 19.132 | 19.631 / 17.93 |
| mix002.oepc | 14.524 / 14.125 | 14.124 / 14.025 |
| mix002.opt | 16.328 / 16.828 | 17.227 / 16.227 |
| mix003.oepc | 16.028 / 15.426 | 15.427 / 15.825 |
| mix003_power.opt_pso.opt_rmo.opt_tso.opt | 14.425 / 14.523 | 14.522 / 14.225 |

Median wall seconds for three alternating pairs of the lifecycle control
went from 0.170 to 0.164. The safe and failing shared heap forwarding
controls went from 0.992 to 0.998 and from 0.826 to 0.821 respectively.
Verdicts matched throughout. These small timing differences do not
establish a speedup. The reduction in the lifecycle control is structural.
