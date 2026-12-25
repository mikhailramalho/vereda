# The range of an ite meets each arm with the condition

`snprintf` with a `*` width or precision of either sign still visited every
byte of the buffer. The width is `v < 0 ? -v : v` and the precision
`v >= 0 ? v : 1`. `Terms::range` took the hull of the arms' ranges, each found
as if the other side could be taken too. There `v` crosses zero, so it has no
unsigned interval, and neither does the ite.

The range of an ite now meets each arm with what the condition says of it. This
applies when the condition compares `x` with a constant, signed or unsigned, and
the arm is `x`, `x` extended the way the comparison reads it, or 0 minus either.
A conjunction gives both of its sides, one level deep: building an ite whose arm
is an ite that shares the other arm joins the two conditions, as
`max(1, v >= 0 ? v : 1)` does. A negated disjunction is read the same way.

The arm's own cached range does not change, since it must hold without the
condition. Only the ite's range is narrower, and it holds wherever the facts of
the query do: on every path without facts, in the query's scratch with them. The
interval is computed in 128 bits. The negation of the least value is 2^(w-1),
which fits, and an interval that still crosses zero gives nothing. An arm that
is never taken keeps the range it had.

The extra work is a constant number of lookups for each ite. The first version
asked the path's facts for each arm before looking at the condition, and the
test that counts those questions failed. They are now asked only after the
condition matches.

User instructions, front end included:

| program | before | after |
| --- | --- | --- |
| the issue's program, 4 KiB buffer | 16.45 G | 0.67 G |
| `snprintf_signed_width_safe`, 32 KiB | 93.4 G | 0.56 G |
| `snprintf_signed_width_false`, 32 KiB | 94.4 G | 0.39 G |
| the 154 other tests named after printf | 52.2 G | 52.0 G |

No verdict changed. Among the 154, two moved by more than a quarter, all of it in
the solver: `lib_sprintf` went from 1.13 G to 0.65 G and `lib_sprintf_false` from
1.03 G to 1.80 G (0.37 s to 0.73 s). The top digit of an `int`'s magnitude is now
computed in 5 bits instead of 6, and the search takes another course. On 15
tests of other kinds the instructions stayed within 1.5% and the formula had the
same size.

Bounding the width from its signed facts in `bufferedIntegers` alone was not
needed, as the general form costs little.

Follow-up issues: none
