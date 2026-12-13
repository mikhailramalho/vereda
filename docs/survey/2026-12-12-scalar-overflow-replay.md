# First signed overflow in a scalar summary

Issue #1296 follows #1146. The summary proves an existential violation
at a modular index. The index in a satisfying model need not be the first
failure for those inputs. With x initially 2147483647 and masked b equal
to 207 in github_5188_bounded, UBSan stops at 2147483619 + 207. The
earlier text fix correctly withheld the symbolic state. We can recover the
state at this addition without changing the query or choosing new inputs.

## What the certificate covers

Analysis accepts a single flat loop in the entry function. The entry block
branches directly to the header and can only mask integer inputs. The two
header phis take a checked signed sum and a decrement by one on the latch.
The add uses an invariant operand and branches on its overflow bit to the
add trap. The only other conditional control in the loop besides the header
test must fold to an edge inside the loop. This covers Clang's redundant
decrement check. The instruction whitelist excludes memory, assumptions,
other calls and additional arithmetic even if no corresponding failure
survived in the trace. A second add after the target can fail on an earlier
trip. Testing its guard only at the target would miss that failure.

For a nonnegative initial signed counter c, the guard x > 0 gives c
trips and x >= 0 gives c + 1. All decrements are defined, including
0 to -1. Require equality with the model's unsigned summary trip count.
For initial accumulator a and nonzero signed stride d, the number k of
successful additions before overflow is

* floor((MAX - a) / d) for positive d
* floor((a - MIN) / (-d)) for negative d.

Widen before subtraction and negation. One extra bit beyond the widest
operand suffices for the entire signed span and the magnitude of MIN.
Monotonicity keeps every earlier result in range. Require k strictly below
the trip count before converting to the index width. At k, substitute into
both header values, the traced failure guard and the selected claim.
Require agreement with a + k d and c - k and a true violation in both
places. Unavailable evidence or an unexpected trace event leaves the
abstract marker in place.

The trap is outside the loop region. Its trace check can follow the body
range, so validation looks for the unique check across the trace. Requiring
an immediate return on the normal exit rules out a competing suffix trap.

The walker stores only terms and trace bounds, separate from nondeterministic
ranges. Rollback drops incomplete metadata. The driver retains expression
graphs for substitution. Text output skips the certified prefix, labels the
zero-based iteration and prints the reached assignments up to the check.
Work scales with trace size and operand widths. The solver, verdict selection
and reach_error witness format are unchanged.

The original case prints k = 10374317, prod = 2147483619 and x = 2137109330.
All 19 sample verdicts agree with main. At both C widths the safe twin
finishes exactly at INT_MAX, and the extra trip in its failing twin reports
INT_MAX + 3. Negative steps, overflow on the first add, competing checks,
multiple loops and a volatile prefix are covered. The unit test also
exercises a threshold of INT_MAX without iterating through the prefix.

Follow-up issues: Extend the prefix proof to additional invariant expressions and jointly certify competing checks.
