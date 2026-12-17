# Keep private struct arrays intact during induction

The ordinary walk can partition an unexposed array into disjoint fields
because the program accesses it through known field offsets. A pointer
from an arbitrary loop header has a wider domain. Its object can be the
array itself and its byte offset can be symbolic. An indirect write then
has no single field to update, and a read from the backing array can
miss a field value.

Use the existing source array throughout the inductive step, including
its prefix, so indirect accesses and direct field accesses share one
representation. This gives up independent field compression in the step.
The reachable base keeps its partitions. Reconstructing source bytes
only when a symbolic pointer appears would also need to reconcile states
already saved at joins.

## Measurements

On f4d4589e0 the private-field regression reached UNKNOWN at bound one
on both widths. With intact arrays both prove at one. Changing the
indirect store to write 7 on iteration three instead of 4 produced a
failure on both versions at both widths.

Of 241 LDV reruns at 49d1f9767 only ni_660x reported an unresolved
field-array write. The five comedi tasks gave four TRUE and one timeout
both on f4d4589e0 and with the change under 64-bit unreach-call and a
60-second limit. The four TRUE results cover 8255 and comedi_parport
under both 32_1 and 43_1a. There are no new benchmark verdicts.

On ni_660x the baseline rejected the step and started base bound three.
The changed serial run spent the remaining time in the first step after
base bound one. Parallel induction reached base bound three. The serial
callback for advancing the base between retries cannot help until the
first walk returns.

Follow-up issues: #2058
