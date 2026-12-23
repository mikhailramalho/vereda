# Charge switch alternatives to the closure work limits

Finite state closure on 63d43e5e7 rejected a switch on a nonconstant
selector above 128 labels, even when only two labels were feasible.
Below that cutoff it copied the caller stack before checking each label.

Use the incoming wrapped range to collect feasible labels in IR order.
A surviving equality is a singleton, so propagate it to all live copies
of the input in the fork. Two labels reaching the same block can still
carry different facts. Exclude the surviving labels from the default
range in the same order. An excluded label outside the incoming range
cannot affect any concrete default input.

Charge the scan to the existing instruction work limit, check the existing
pending limit before allocating states and charge only surviving forks
to the live-stack copy budget. An exhausted budget still falls back to
ordinary verification. No partial list can justify a proof.

## Measurements

A direct LLVM probe loops over a fresh unsigned input checked against
an upper bound, dispatches alternating labels to two blocks with a
fallthrough edge, and calls reach_error on the default edge. These are
mean times over 25 calls to stateClosure, excluding parsing.

| Labels | Feasible labels | Main | Change |
| ---: | ---: | ---: | ---: |
| 127 | 2 | 197 µs | 36 µs |
| 128 | 2 | 194 µs | 35 µs |
| 129 | 2 | fallback | 34 µs |
| 8192 | 2 | fallback | 553 µs |
| 128 | 128 | 2.23 ms | 2.23 ms |
| 129 | 129 | fallback | 2.23 ms |

For 129 labels, sending the final case to the error returned replay
input 128. Allowing one additional input returned 129 on the default.
With 2049 feasible labels the pending-state limit forced fallback.

A C variant of kinduction_state_closure_safe dispatches unsigned inputs
below two in a noinline helper. Even and odd cases assign opposite
pairs of globals. In nine alternating runs of the verifier on Clang 23
IR with incremental k-induction and unreach-call, the median was 9 ms
on both builds at 127 and 128 labels. At 129 labels the median fell
from 15 to 9 ms and at 512 from 18 to 10 ms. Both builds proved TRUE.
The change avoided the ordinary induction step in the latter two cases.

No additional competition verdict was established. The ECA 2012 C
sources have no case labels. As a large-switch control,
uthash_SFH_test9-2.i at 32 bits still reached the default bound 384
without a verdict on both builds.

Follow-up issues: none.
