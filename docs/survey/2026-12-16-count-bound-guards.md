# Count bounds across different loop guards

All five examples in #1945 return UNKNOWN through k = 16 on `df412412d`
with both signed and unsigned inputs. With the extra recurrence candidates
all ten prove at k = 1. The signed tests retain the nonnegative input guard.

## Proposals

The additional recurrence pass normalizes the comparison along the
continuing edge, including swapped operands and inverse exit tests. It
looks for an index stepping by one in either direction and a zero-based
sum updated by adding a bounded expression. ScalarEvolution supplies
the unsigned maximum of the increment. This information only selects
proposals. The walker checks entry and preservation against the original
program, including the first iteration of a bottom-tested loop.

| Loop shape | Header claims for the examples |
| --- | --- |
| Continue while i != n | s <= i and i <= n |
| Count down from n | s + i <= n |
| Test the updated index at the bottom | s <= i and i < n |
| Start inner j at outer i | s <= j and j <= n |
| Add i & 3 | s <= 3*i and i <= n |

The nested example can use the stronger relation `s <= j - i`. In a
local trial, carrying the extra symbolic operand through induction took
13.8 seconds for the unsigned example. The sufficient bound `s <= j`
took 2.3 seconds. Both times are verifier totals from runs with all ten
examples launched concurrently.

A downward step counts the distance from the incoming index. At scale m,
the proposal tests the sign of `m*start - m*i - s`. For b-bit operands
and a scale of bit length a, the magnitude is at most
`(m + 1) * (2^b - 1) < 2^(a+b)`. The candidate zero-extends operands
and reserves a further sign bit, using at least 64 bits. The original C
product still wraps at its own width.

## Negative controls

Four additional tests get counterexamples. They use a faster increment,
a countdown starting above the limit, a bottom test whose first iteration
can violate the assertion at n = 0, and a scaled product that wraps to
zero at n = 4 while the sum remains positive.

A build combining this change with the candidate generator from
#1946 at `2f0894e2e` proved both signed and unsigned versions of all 29
distinct loop shapes in the #1944 sample at a maximum bound of 16.

Follow-up issues: none
