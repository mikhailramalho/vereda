# Decide conditional chain failures directly in exact order

A failure after a proof conditional on the address chain needs an exact
decision. Checking the conditional proofs separately destroys the current
model and requires a second exact query regardless of the result. Instead
use the existing exact decision pass immediately. A bound cut still advances
the search, and a failure with no conditional proofs still uses its model.

Release build, LLVM 23.1.6, Bitwuzla 0.11.1, seconds on 4c99a06d5.
The exact control disables deferFreeOrder in the driver. The reuse prototype
kept the preliminary query and used its model if the earliest conditional
claim failed. These are single runs under varying load.

| Test | main | reuse | direct replay | exact control |
| --- | ---: | ---: | ---: | ---: |
| chain_order_results, both RUNs combined | 5.11 | 3.89 | 2.03 | 3.17 |
| assertion, 72 globals | 66.87 | 46.99 | 16.78 | 18.29 |
| memory safety, 72 globals | 94.30 | 38.07 | 53.06 | 18.59 |

The larger probes reconstruct the issue cases from chain_order_results
and chain_order_memkind by extending the g0 through g31 declarations and
pad tests through g71 and running at default width with the respective
properties. They report main.assertion.1 and FALSE_DEREF. A concurrent
repeat of direct replay versus exact gave 1.60 vs 1.73 seconds combined,
16.38 vs 16.46 and 50.01 vs 16.67 respectively. The memory safety case
still costs more than exact alone. The original external probes were
unavailable. All 23 focused CTests passed.

Follow-up issues: #2312
