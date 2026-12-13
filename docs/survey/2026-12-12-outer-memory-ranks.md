# Ranking through child exits, global cells and synthesized weights

Issue #1057 describes three limitations. At the revision tested, the verifier
already promotes some private cells and entry globals, simplifies certain
nested loops after promotion, and tries weights visible in an exit comparison.
The remaining cases can be reproduced with a breakable child loop, two global
counters updated by a helper, and a pair of counters with no weighted exit
test. Main gives UNKNOWN on each at both data models.

## A transition covering all finite child executions

The scalar proof starts at an arbitrary header. A child may exit on its
first visit, after many backedges, or through a break. In all cases there
is a last header visit. At each child entry reuse the induction walk's
arbitrary iteration. Forget the child's header phis and the contents of
objects it can write, preserve the incoming guard and invariant inputs,
and walk the body, collecting every exit. Discard only the edges returning
to that child's header. Apply the same construction recursively. By induction
on nesting depth this includes every finite execution, even when a descendant
branches directly out of multiple loops. Spurious exits may prevent a proof.

Use this only in the audited scalar transition. The ordinary prefix walk
can truncate children, so it remains restricted to a single leaf loop.
Termination still requires a separate proof for every loop. In particular,
a child with no exits cannot establish whole-program termination by making
the parent transition empty.

A refutation needs a reachable cycle. For a sole top-level loop in the
entry frame, the concrete register walk can compare two outer headers
even with children. Require the original and prepared register audits,
no calls with bodies and no eligible child summaries. The register walk
disables arbitrary remaining iterations. A cut path cannot contribute an
outer backedge. The snapshot includes all outer phis and the global bytes
written anywhere in the nest. Never identify visits to a child across
different outer iterations.

## Memory as part of the rank

Allow plain, whole-cell integer accesses to fixed mutable globals in the
body audit. Every access must name its global directly with the matching
byte-sized integer type. The existing rules on calls still apply. Allocate
global identities but start with arbitrary bytes, including for read-only
inputs to this loop. No initializer is assumed on re-entry. Read each cell
from the arbitrary pre-state and from the merged backedge memory. Those
terms join the header phis as candidates. This keeps store order, conditional
writes and repeated loads in the existing memory semantics. The normal
walk and its memory checks are unchanged.

## Two-variable coefficient synthesis

After the existing candidates fail, choose signed or unsigned interpretation
and orient the two components independently. For positive integer weights
p and q, a counterexample with oriented decreases dx and dy requires
`(p/q) dx + dy > 0`. Both nonpositive makes the orientation impossible.
Opposite signs impose a strict rational lower or upper bound. Intersect
these bounds starting at zero and infinity, represented by 0/1 and 1/0.
The mediant of the two endpoints lies strictly inside a nonempty interval.
Each new refuting model excludes that choice, so a bound improves among
finitely many differences. Missing models cannot justify a proof.

For W-bit inputs, W+2 bits hold signed differences and the sums of two
endpoint magnitudes. Compare fractions with double-width cross products.
With B active coefficient bits, each product has magnitude below 2^(W+B).
The sum or difference fits a signed W+B+2 bit result. Extend operands before
multiplication in both the solver query and the cached model evaluation.
The original updates retain their modular widths. Only UNSAT of a continuing
transition violating strict descent proves a rank. Constant in-range left
shifts are also total in the flag-stripped integer semantics.

The regression with changes (-2,3) and (3,-5) requires a ratio strictly
between 3/2 and 5/3. The rank 8x+5y decreases by one on either branch.
Reversing the first update on the second branch instead yields a cycle.

## Validation

The three new safe cases and the existing outer loop now give TRUE at both
widths. The nested controls give FALSE_TERMINATION, including the control
whose third inner backedge permits an unchanged outer state. The two
alternating cycle controls retain FALSE_TERMINATION. Sanitized safe binaries
exited cleanly and the controls repeated without diagnostics. The sandbox
required i386 emulation for 32-bit binaries.

Across 60 files and 140 configurations the supplied main binary had 58
successes, 24 failures and 58 unknowns. All decided results were retained.
Sixteen unknowns became successes and four became failures. Eight of the
successes are supporting-invariant tests already expected to pass in this
checkout. Both label halves were completed in sections, with 5453 tests
passing including isolated retries and eight existing skips.

Follow-up issues: Relate child exit values to their entry state when arbitrary header values lose needed facts. Extend memory ranks to proved stable indirect cells and synthesis to three or more components.
