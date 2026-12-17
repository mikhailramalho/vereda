# Foreign pointer assignments in safety induction

For #1591 I reran the four 32_1 preprocessed inputs from the
[original survey](2026-12-11-foreign-callee-writes.md) at 1ae21e21d
and with this change. Each used LP64, unreach-call, incremental BMC,
k-induction, a maximum bound of one and a 30 second deadline. Chicony,
Sunplus, Nova-T and sddr55 all proved on both builds. In each case
invariant global loads exclude every error call before the step runs.
These tasks therefore give no evidence for narrowing callback storage.

[Earlier work](2026-12-12-foreign-write-shapes.md) covered acyclic phis
and fixed source slots. The safety header now follows formal arguments,
phi and select roots, with callback and library effects covered by #1998
and #2019. The scalar provenance work in #2020 concerns which stores
can introduce edges. A separate gap remained in where pointer stores
can land. A helper storing a global address through a formal lost the
whole-slot treatment available for a direct store. A subsequent load
through that slot could force a conservative full header.

Use the same constant-offset and caller traversal as scalar ranges
to collect every destination of an eligible pointer store. Each must
fit entirely in a defined mutable global. Any unsupported actual
discards the whole tentative set and restores ordinary root handling.
The existing memory checks for overlap and aliases still apply. Each
slot may retain its old value or take a stored value, and the new
targets join the write set for slots loaded in the loop. Independent
choices overapproximate correlations between call sites.

The LLVM unit checks two offsets and rollback with an owner argument.
The new C controls forward two different slots through the same helper.
Both builds prove the safe control at bound one and detect the third
increment through the second slot on ILP32 and LP64. In a single local
run verifier time for the safe control fell from 1.104 and 4.134 seconds
respectively to 0.015 seconds on each width. The verdicts are unchanged.
This change does not infer bounds from assumptions or change the
separate transition analysis used for termination.

Follow-up issues: #1898 covers callback-owned storage, transitive
foreign loads and more general mutable slot identities.
