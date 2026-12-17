# Simple paths and excluded values

The finite-cell retry recomputes intervals to select pairs of changing
cells. It lost the active call options on that second analysis. Treating
a declaration of reach_error as a returning opaque call can erase bounds
from the first analysis. Both attempts now use the same unreach-call
and multiple-property settings.

Use the existing pair selection and constants. Propose x != c for each
literal independently, and x != y once per pair with overlapping ranges.
The latter is x - y in the wrapping interval [1,0), exact at any common
bit width. Skip disjoint pairs because their scalar bounds already
suggest distinct values. Entry and step checks can discard any proposal,
including the scalar bounds. Repetition checks retain every state component.

## Regression controls

On both ILP32 and LP64, main b14991e8f returns UNKNOWN through bound 2
for both safe examples. The change proves both at 1. In the reconstruction
of the counter example, excluding 1 and 2 together isolates the reachable
cycle through 0 and 3. The step rejects the claim that the counter never
reaches 10. In the second example two counters rotate modulo eight. A
reset can change their distance and parity but leaves them distinct.
Changing the transition into the other cycle or resetting the counters
to equal values produces a failure with both versions at both widths.

## Paired ECA measurements

Compare main b14991e8f with the same revision plus the exclusions and
call-option fix. Both use SV-Benchmarks eb5dbd4c217, ILP32, unreach-call,
k-induction with simple paths through bound 2, and no witness output.
Run each task once per version, reversing the order for odd label numbers.
Wall limits include compilation. Use five seconds for all 540 tasks in
Problems 01–09 (362 TRUE and 178 FALSE), and 100 seconds for the first
TRUE label in lexical order from each of Problems 10–19.

| Problems | Tasks | Both proved | Both UNKNOWN | Both timed out | Main alone finished | Change alone finished |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 01–02 | 120 | 100 | 20 | 0 | 0 | 0 |
| 03 | 60 | 12 | 0 | 44 | 3 | 1 |
| 04–09 | 360 | 0 | 0 | 360 | 0 | 0 |
| 10–19 | 10 | 2 | 0 | 8 | 0 | 0 |

The table counts a timeout whenever the process missed the deadline,
even if it had already printed a verdict. On Problem03, main alone
finished labels 10, 30 and 56, and the change alone finished label 29.
All four proved before the retry in both versions when repeated with
a 30-second limit. Across the 540 constant-assignment tasks this brings
both versions to 116 proofs, 20 UNKNOWN and 404 timeouts. Neither
version found a violation. The time limits leave coverage beyond these
results undetermined.

Both versions proved Problem10 label 00 and Problem14 label 00 at 1.
Seven arithmetic cases timed out during the first inductive solve in
both versions. Problem16 label 02 shows the cost of extra proposals.
Main reached the second inductive solve at bound 2. The change was
still retrying bound 1 with seven literal exclusions and a16 != a12.
The initial scalar bounds in both runs covered a15, a16 and a12,
leaving the arithmetic update of a18 outside that pair family.
The measured proof gains are confined to the regression controls.

Follow-up issues: #2021
