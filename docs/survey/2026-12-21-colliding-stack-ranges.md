# Avoid quadratic refinement of dense stack collisions

The [first revision](2026-12-21-stack-layout-and-step-cost.md) passed
the time thresholds on csmith04. Three repeats confirmed a remaining
slowdown. On 3ccdf8fd9 and 198811bd6 the wall times in seconds were
2.35 vs 3.77, 2.21 vs 3.48 and 2.44 vs 4.12. Peak memory rose from
174–176 MB to 296 MB.

## What the model revealed

At bound 16 the relaxed model violated 1249 of 9486 deferred stack
separations. Adding all violated pairs at once turns many unconstrained
equal bases into a large unordered placement problem. Learning a
spanning forest of collisions per round was slower still. The next
model violated 1199 pairs, then 1150, then 1102. Successive rounds
moved too few objects.

When there are more collisions than distinct bases involved, try a
single chain of the conflicting ranges in encounter order. A chain
needs one comparison per adjacent pair. Only a failed model validation
can trigger this attempt, so queries such as floppy that already have
valid placements pay no extra solve.

The chain joins the original assumptions for one backend call. Any SAT
model must still satisfy every applicable separation. On UNSAT or
UNKNOWN under the temporary order, retry the original query within
its original deadline. Only that unrestricted query can supply an
UNSAT answer or a core. If validation fails again, learn the ordinary
pair constraints. The chain never becomes a layout axiom.

## Checks

Three repeats with the ordered retry took 2.30, 2.34 and 2.30 seconds
against 2.35, 2.32 and 2.34 on main. Peak memory was 179 MB against
174–175 MB. The ordered retry resolved all 1249 conflicts in one round.
The heap and stack provenance unit also exercises an infeasible order.
At both widths all six pairs initially collide. A non-strict comparison
forces the reverse of the suggested order once separated. The exact
query remains SAT. Forcing two live bases equal then gives UNSAT,
and dropping the assumption restores SAT.

Follow-up issues: #2262
