# Refuse a possible callback only where a run reaches it

The termination prover refuses a program that calls a function without a body
when some function's address is taken: the outside code may call back into the
program and run a loop forever. It looked at every call the program contains,
also those no run reaches, and answered UNKNOWN before walking the program.

In the driver `n411` the init function always fails, as the addresses it tests
are never set. The loop that calls the driver's functions never starts, and the
indirect calls in it are dead code.

## What changed

The prover now keeps this reason apart from the others, such as a `longjmp`,
inline assembly or a constructor. The others still end the run at once. A
possible callback alone lets the walk go on, and the walk answers UNKNOWN when
it reaches such a call on a path it cannot rule out.

## Soundness

No proof without a walk uses the new route: a possible callback still counts as
a reason against each of them. A walk gives TRUE only when it has covered every
path up to its end, and each call goes through one place, which holds the check.
A path condition that the walker cannot fold to false counts as reached, so an
unclear case stays UNKNOWN.

The prover used to keep only its first reason. A `longjmp` after a possible
callback was then hidden, which did not matter while both ended the run. Now it
would, so the reasons are separate, and a test covers that case.

## Gain

35 termination tasks of the nightly of 2026-12-24 contain such a call. The 27
that already had a verdict keep it. Of the other 8, three drivers now give the
expected TRUE in about a second: `n411` and both `turbografx` tasks. Two reach
the call and stay UNKNOWN, one stops at inline assembly, and two walk until
the time limit instead of giving up at once.

Follow-up issues: none
