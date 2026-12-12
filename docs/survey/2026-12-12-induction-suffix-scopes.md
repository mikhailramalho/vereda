# Solver scopes for the checked induction suffix (#1078)

The FAILED example in `kinduction_rebuild_false.c` takes two steps on
main. At both pointer widths it walks bounds 1 and 3 from scratch. The
safe example already proves at 1. The new `kinduction_scope` pair makes
both outcomes go through a second step. On the safe path the reachable
values alternate between 0 and 5. A single arbitrary iteration still
admits an exit at 4. The twin counts up to 4 and can actually exit there.

## What a checkpoint owns

The step visits the exit code even during a hypothesis. It can therefore
create layout facts about several allocations before reaching the checked
iteration. Those facts belong to the prefix. The checked iteration and
its exits can allocate again, including in callers. A later replay can
use the same object numbers for different sizes. Keeping both sets of
table rows can make the solver inconsistent and prove a false property.

The induction checkpoint publishes any pending prefix layout, pushes one
solver level and records the lengths of the assertion and definition
lists. At the next advance it pops the level, truncates the assertions
and restores the memory frontier. This includes the placement cursor,
the lazy base and size arrays, published rows and the placement bit of
each prefix object. An address can be observed for the first time in the
suffix even when the object count stays unchanged. Address caches are
invalidated in that case too. Fresh allocation symbols keep distinct
names. Reused input symbols see only the prefix's path constraints.

Retraction invalidates cached UNSAT guards. The constraint epoch advances
on retraction so cached SAT answers also expire. If solver renewal has
already removed the pushed level, the recorded generation changes and
rollback renews from the shortened list. The usual step keeps its solver.
Ordinary incremental BMC retains the epoch guard. The existing restrictions
on where the induction walk can checkpoint are unchanged.

## Definitions that survive replay

The earlier [study of rebuilding](2026-12-12-step-resume-global-constraints.md)
describes retracting definitions together with their cached terms. Here
the term arena stays live. A cached division or array read can bypass the
builder that first asserted its equation. Consequently the step reasserts
definitions added since the push after popping the suffix. Exact division
and floating-point refinement also continues to cover all built terms.

Only facts that hold for every interpretation of the program inputs under
the operation's semantics qualify. The exact quotient satisfies the
constant-divisor bounds and residual equation. IEEE operations satisfy
the recorded NaN implications. A lambda array has its own fresh symbol
and the defining read is valid at every index, including a partial havoc's
unchanged elements. Its arbitrary elements stay free. These definitions
can always be satisfied by interpreting the operations and arrays as
specified. Allocation order, table rows and walk-specific assumptions
stay on the retractable list.

## Checks

The incremental unit test adds a contradiction after comparing each
bound with a fresh walk and demands satisfiability after the next advance.
It also reuses a 16-byte object's ID for 24 bytes, creates symbolic tables
both before and after the checkpoint, observes a deferred prefix address,
and checks a cached quotient and lambda read, with and without renewal.

At both widths the two named examples and the new pair agree with main.
All three that reach bound 3 resume there. The original safe example proves at 1
and the new one proves at 3. Both failing programs retain their
counterexamples. Clang ASan and UBSan agreed on a four-iteration run
of the new twins at both widths, using qemu-i386 for ILP32. Across
the two halves of the Vereda label, 5,364 tests passed and eight
existing KNOWNBUG or FUTURE cases were skipped. No test failed after
rerunning the native sanitizer check without the verifier's memory cap.

Follow-up issues: None for #1078. Base BMC still rebuilds after suffix assertions.
