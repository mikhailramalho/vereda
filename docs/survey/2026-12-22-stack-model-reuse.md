# Reuse asserted layout constraints and model sources

Track deferred separation indices as their exact constraints enter the
solver. A marked rollback undoes the suffix of that log even if a prefix
pair was first asserted inside the suffix. Renewal replays the constraints.
A direct backend pop or another term builder sharing the backend has no
matching log position, so invalidate the affected builder’s assertion flags
conservatively. A raw pop may leave duplicate log entries until an enclosing
marked rollback. All model validation still finishes before adding refinements.

Model values now have stable addresses in a deque. Deferred slices query the
whole floating source through the same cache. Counterexample ordering looks
up clocks before sorting, retaining stable order and missing-clock precedence.

Three paired release-build probes on 76baac707 gave these median times.

| Probe | Main | Change |
| --- | ---: | ---: |
| 200 SAT checks after forcing 20,000 repeated separation entries into the solver | 397.52 ms | 9.65 ms |
| Eight models reading eight bytes each from 600 unconstrained native doubles | 64.16 ms | 12.28 ms |

These isolate validation and model access. The first probe repeats one
pair deliberately and the floating probe returned zero throughout.
Clock sorting has no separate timing.

Follow-up issues: none.
