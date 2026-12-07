# Arithmetic in repeated-state non-termination proofs (#39, step two)

The first step (PR #1037) proved non-termination from a repeated loop-header
state only for loops without arithmetic. Both audits
(`recurrentRegisterInput` before preparation, `Walk::recurrentRegisters`
after) now also admit `add`, `sub` and `mul`, and `shl`, `lshr` and `ashr`
by a constant smaller than the width. These are total in LLVM: without
flags they wrap (C17 6.2.5p9 for unsigned arithmetic), and a constant
in-range count keeps a shift defined (C17 6.5.7p3). The input audit still
rejects any instruction with a poison-generating flag first, so a signed C
`x + 1` (which carries `nsw`) and `exact`, `nuw` or `disjoint` operations
stay refused. Division, remainder and variable shifts stay refused.

`termination_narrow_counter_unknown.c`, an `unsigned char` counter that stays
below 300 forever, now gives FALSE_TERMINATION and is renamed `_false`, with
a terminating counterpart.

## Measurements

The 1,031 expected-false termination tasks and 64 expected-true controls,
unwind 1, two runs per binary in opposite orders, against PR #1037: one
task gains FALSE_TERMINATION (termination-input-range-derived/guardless_stall,
whose live counter stalls once `n >= 8`), none lost, no wrong verdict, CPU
equal (740.0 s against 740.2 s). Loops such as `x = x + 2` from an odd start
still need a bound as long as their period to see a repeated state.
