# Residual transition equalities

In an exitless loop, the step can extend a conditional stride before
adding it while the closed form distributes the extension across the
two alternatives. Both forms advance the same register. Subtracting
them in the register's ring cancels the common products of the visit
index and the stride. Previously any nonzero residue sent the original
nonlinear comparison back to the solver.

Retain the residue as an equality if each term has at most one
bit-vector factor in addition to its Boolean indicators. Check it under
the same path guard. If collection fails or a symbolic product remains,
use the original comparison. A unit test checks solver equivalence and
both possible outcomes with an unconstrained stride selector.

On the review example, plain LP64 exceeded 30 seconds inside the
transition proof. The integrated release build finds the violation in
28 ms with either architecture and 29 ms under the LP64 wrapper. Both
witnesses supply zero for the two inputs, which reaches the indicated
target under native UBSan replay.

Follow-up issues: none.
