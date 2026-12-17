# Correlated global updates (#1756)

The earlier global step lost the identity of a variable trip count, rejected a
second store outright and expected one fixed destination. It also needed a saved
load to see a start assigned in a separate initializer. Four reductions isolate
these effects. Each safe program returned UNKNOWN at bound 4 on 1ae21e21d for
both ILP32 and LP64. Each twin changes the coefficient in the assertion and
returned FAILED on both widths.

## Proposals

For an additive store with several possible whole scalar destinations, the
sum changes by the same amount whichever destination is chosen. Andersen
hints supply operands for this sum. Even incomplete hints are safe here
because the step checks the equation on actual memory at entry and after
one iteration. This uses equal-width integer cells with constant initial
values in the dynamic-target test.

When SCEV gives a single symbolic backedge count for a store after the
exit test, carry its SSA value through direct argument bindings. If a
caller phi adds that same value, a step of d per callee iteration suggests
g - g0 = d * (phi - phi0) in wrapping arithmetic. The count can change
on each invocation. This is a header relation only. The callee still has
its own proof obligations. The regression uses counts from zero to three.

Fixed additive effects on the same cells compose by addition, projecting
to the common low bits for sliced writes. An unrecognized direct write
still invalidates the step. A dominating call that stores a constant or
formal in the global supplies a possible start via the actual argument.
This preserves the original initializer and snapshot proposals. The two
expanded loop copies in the regression get starts 7 and 13 independently.

## Measurements

With LLVM 23.1.6, unreach-call and k-induction through bound 4, both widths
now prove all four safe reductions. The symbolic count needs bound 4.
All eight failing runs remain FAILED. These are targeted coverage gains.

All 130 focused CTest runs passed, including the previous global-step tests
and nested counter, callee and global havoc cases. Native Clang ASan and
UBSan replays selected both destinations, both initialization branches
and counts 3, 2 and 0. The safe cases exited zero and all twins reached
the error stub (exit 77), with no sanitizer diagnostic.

In SV-Benchmarks loops-crafted-1 using ILP32 and unreach-call, loopv1,
loopv3 and vnew2 kept their bound-1 proofs. Single-run verifier times
in seconds were 0.903 to 0.909, 0.024 to 0.025 and 0.737 to 0.735,
respectively. The measurements are a verdict check on a shared host.
The iftelse comparison produced no verdict within 90 seconds on either build.
