# Base turns wait while inductive steps close

Issue #2661: thirteen Intel TDX `*safety_requirement_havoc_object` tasks,
expected true, got no answer in 300 s.

## Cause

When a step meets a reachable cut at an inner loop, the driver first moves the
base to its next bound and then retries the step with the loop's transition.
#1924 added this for the softsign networks of #1820, whose steps kept
retrying at depth one while the base stood still. There is one step per loop
header, and each started without the transitions the others had found at the
same depth. In the TDX harness a dozen loops of `main` fill arrays through the
same two helpers, so each step met the same cut and each cut doubled the base.
It reached 4095, where loops of 2048 elements open and the solve does not end.
Every one of those steps held at depth one once it was retried.

## Change

A step now starts with the transitions that closed other steps at its depth.
If it holds, the base turn its cut would have given is deferred, not taken.
The base takes all deferred turns when a step fails, or when a step's division
abstraction is satisfiable and only the exact query is left. The first cut at
a loop still gives the base its turn at once, as #1924 wants.

A proof needs the base checked up to the step's depth and every step to hold.
The main loop checks the base at each bound k before any step runs at depth
min(k, limit), and skips that only when the base already stands at k or more.
The deferred turns only took the base past that point, so leaving them out
drops no check a proof uses. A counterexample still comes only from the base.

Taking the deferred turns only after the exact query was tried first. The
cover tasks then paid for that query twice, about 23 s each, and three more
missed the 60 s limit. Counting a turn for every transition a step was given, used or
not, made the base run ahead in steps that never reach the loop; the walker
now says which ones it used.

## Measurements

Wrapper with incremental BMC and k-induction, CPU seconds, one run each.

| Tasks | Main | Now |
| --- | --- | --- |
| 13 of the issue, 300 s limit | none of the 5 run | 13 TRUE, 2 to 44 s |
| 24 softsign and tanh networks, false, 60 s | 24 FALSE | 24 FALSE, same work |
| 39 nested-loop tasks, 60 s | 38 answered | the same 38, same work, and one more at 56 s |
| 37 TDX cover tasks main answers, false, 60 s | 37 FALSE, median 8 s | 36 FALSE, median 25 s |
| 4 TDX `tdh_sys_init` safety tasks, true, 60 s | 4 TRUE, 12 to 15 s | 4 TRUE, 20 to 26 s |

The cover task missing at 60 s, `tdh_mng_key_freeid__invalid_state_tdr_metadata`,
took 50 s on main and now takes 114 s. No verdict changed.

The cover tasks are the cost. In the logs read, main finds the failure at
bound 4095, which the jumps reached before the last step was tried. Now that
step is tried first, and in the run timed its query took 25 of 32 s.

Follow-up issues: none
