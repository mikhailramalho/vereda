# Signed limits between induction retries (#1993)

Both SpamAssassin tasks request comparison candidates at induction
depth one. On 7dff0608c the intervening base query at bound 15 is still
solving when the 60 second limit expires. Changing the bound sequence
as in #2050 would also change when a deeper error is found. Keep the
existing retry and base progress rules.

The inner loop checks an index and its increments against the buffer
size after testing a stricter limit. Record signed comparisons of the
form `a < y - d` in the path order facts. At each use, check that the
current lower bound on `y` leaves room for subtraction. When it does,
`a + i < y` holds for every unsigned increment from zero through `d`.
Indeed, the mathematical sum lies between the signed minimum and
`y - 1`, so its machine representation has the same signed value.

The index itself may already contain a wrapping addition. Subtract
the two constant offsets modulo the operand width to obtain the
increment from the actual compared value. As with other path bounds,
this rule applies through 64 bits. Restoring a path can remove either
the comparison or the lower bound.

## Measurements

Each run used the YAML unreach-call property, ILP32, incremental BMC
and sequential k-induction. Wall seconds include compilation. The
revised build includes main through 2b7401fe9.

| Input | Original | Revised | Solve at 15 | Solve at 31 |
| --- | --- | --- | ---: | ---: |
| SpamAssassin-loop.i | timeout | TRUE in 33.36 s | 6.33 s | 20.29 s |
| SpamAssassin-loop.i.v+cfa-reducer.c | timeout | TRUE in 17.72 s | 4.05 s | 6.36 s |

Both runs checked bounds 3, 7, 15 and 31 between retries and proved
safety at induction depth one. The new safe regression previously
needed one solver check and now folds during the walk. Its wraparound
control still reports a reachable error. A four-bit enumeration checks
the implication against concrete values, including modular offsets,
and wider tests restore paths that lose the lower bound.

Follow-up issues: none
