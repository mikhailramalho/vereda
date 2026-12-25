# Shape matchers in the loader: what was generalized and what was not

Recorded 2026-12-25. Four matchers in `src/ir/load.cpp` accepted only the
exact IR clang emits before optimisation.

## Changed

`restrictLassoRecords` places an access by its byte offset. The variable part
must move by whole records, and the constant part gives the row and the
field. Index arithmetic is modulo the address width, as the address itself
is, so the row is exact. Fields that overlap in part, or that are read with
two types, still refuse the split.

A float cast loses its check when the dominating branches leave the operand
a range that fits the target. This is a proof about the value, so it does not
matter whether clang or the program wrote a branch.

`guardsAbs` looks for a select with clang's `nosanitize` mark that chooses
between x and its negation. At -O2 the hand-written `m = -x; x < 0 ? m : x`
has the same code as `abs`, without the mark. The mark alone is not enough:
in `abs(-a)` the result of `-a` goes into the marked select too.

`nameSanitizerChecks` skips operations of another kind than the trap's. The
branch, not the operation found, decides that a division trap checks only the
divisor: an unused signed division may be gone while its trap stays, and the
next division may be unsigned.

## Not changed

`lowerArrayGuards` drops clang's subscript traps, as the walker checks the
access. The walker checks against the whole object only. In `int a[4][4]`,
`a[0][5]` built with a trap shared by several subscripts is reported today;
dropping shared traps too would lose that report.

The split of a signed shift's trap into overflow and undefined shift still
needs clang's unoptimised form. After optimisation nothing ties the trap to
one shift, so the split could take its operands from another.

`abs(INT_MIN)` with a constant folds to a trap on a constant branch and keeps
the name of a negation.

Follow-up issues: none
