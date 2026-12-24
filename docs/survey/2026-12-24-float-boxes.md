# Refuting floating-point claims over boxes of inputs

The exact bit-level query for floating-point code can stall on small
networks and polynomials, whose claims often need only the range of each
result. Before the solver runs, `src/solver/float_boxes.cpp` now evaluates
the claim over a box: one range per input, rounded outwards. A claim that is
false over the whole box is refuted. Otherwise the box shrinks to what the
claim's own comparisons need, and one input is halved. A point where the claim
holds ends the search. It never counts as a violation of the program: the
solver still decides that. It can only raise the bound, or leave the inductive
step unproved.

## When a box is split

"Open" counts the conditions without a value plus the exponents that the
results still range over. A halving that refutes one half is always kept.

- Linear rule: when both halves stay, together they must leave less open than
  the whole box. The number of such splits is at most what the first box
  leaves open. It runs in the base case and the inductive step, before the
  abstract query.
- Branching rule: each half alone must leave less open than the whole box. It
  runs in the base case only, after the abstract query and before the exact
  one. It ends, but the number of boxes can be exponential in the open count,
  and nothing caps it.

Both rules stop where splitting cannot help. A claim without a floating-point
value is evaluated once. Branching also stops at a point that fails its claim
only by a tie, as `tanhf(x) <= 1` does where the result is 1. There is no time
limit and no box count.

## Measurements

Against d17259f44. The 63 tasks are ones an early version moved from timeout
to TRUE, so they favour this change; the base was not rerun on all of them.
The 244 are control tasks the base solves without induction. Times are sums
over the set, timeouts included.

| | Base | Linear rule only | Both rules |
|---|---:|---:|---:|
| 63 tasks, k-induction, 60 s | not rerun | 18 | 49 |
| 63 tasks, bounds only, 60 s | not rerun | 19 | 58 |
| 244 tasks, k-induction, 30 s | 241, 403 s | 241, 381 s | 242, 226 s |
| 244 tasks, bounds only, 30 s | 244, 340 s | 244, 269 s | 243, 148 s |

Of the 29 tasks that branching gained under k-induction in an earlier
version, 27 are `sll` networks and 2 are `newton` tasks.

## Costs

`prop_bool_v8_c8_unsafe` is lost. The base finds the bug in 19 s, or 35 s with
k-induction; both rules together time out at 120 s in either mode. The time
goes to the branching search at bound 1, with 8 inputs and 346 nodes. The
linear rule alone takes 18 s and 32 s. No rule that stops this search without
a limit is known.

Two tasks took far longer in an earlier version and may still: `c4` went from
1.4 s with the linear rule to 69 s with both, and `c4_5safe` from 2.8 s to no
answer in 120 s. They were not measured again.

Of 150 random `hardness` tasks at 40 s, 145 were proved and five timed out.
Three of the five had been proved earlier by the base; at 90 s all three
builds prove them, on a loaded machine.

## Checks

21,343 random refutations were confirmed by the solver, for both rules and for
claims that share terms. Of 102 networks known to fail, 101 gave FALSE, one
timed out and none gave TRUE. The unit test runs each operation with NaN and
other special numbers in each position. Unknown rounding modes, x87 formats, a
divisor range containing zero, `fp.rem` and out-of-range conversions take any
value.

The suite of 16,450 tests had no failures and skipped the same 2,661 tests as
the base. `27_exStbFb` and `lib_tanhf` stalled before the two stopping rules
above and take 1.3 s and 0.7 s with them.

The stage rules in `docs/architecture.md` keep LLVM headers out of `solver`.
This file breaks that, because it reads Bitwuzla's terms and uses LLVM's
number types.

Follow-up issues: none
