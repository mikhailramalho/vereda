# Trace replay in model order

Before this change only the counterexample printer sorted clocked events.
A thread visited first by the walker can run last in the solver's model.
Selection could then report a later claim or witness generation could
refuse a valid prefix because of a later abstract scalar step.

The replay visitor uses stable unsigned clock order with the unclocked
setup first. A summary is a sequential template, so it travels as one
range. Template indices still refer to the original trace. The search
for subsequent uses of a nondeterministic call follows replay order.
Sequential traces need no permutation. Clocked traces build one per
consumer, so the temporary index lives only for the traversal.

Selection and diagnostics inspect the model's chosen iteration. A YAML
witness also instantiates the observed input prefix, including intervening
calls at reused sites and respecting a resumed lower bound. The driver
uses the same scalar cutoff to decide whether exact replay is necessary.
Data race witnesses still identify the unordered pair directly.

## Checks

On ab797da6b, linking the old selection code into the new native test
chose claim 0 instead of the earlier claim 1. Linking the old YAML writer
separately rejected the witness. Shared replay selects claim 1 and emits
input 11 before the target, excluding the later 22. Moving an abstract
step ahead of the target correctly blocks replay. A resumed range moved
ahead of a reused site emits 12, 13 and 77 in order.

The checkpoint, nested symbolic, periodic symbolic stride and input stop
violation tests produced the same verdicts, waypoint types, source lines
and values as main on both ILP32 and LP64.

Follow-up issues: none.
