# Reachability in exitless integer loops

The [exit census](2026-12-25-off-header-exits.md) for #2752 found very
few affine exitless candidates. This extension addresses the remaining
reproducer. No new SV-COMP verdict is claimed.

## Why a single arbitrary visit suffices

For a fixed loop entry, each affine integer header value at visit n is
start + n times step modulo 2 raised to its own bit width. The vector
repeats after 2 raised to the maximum width. Use one extra bit for the
exclusive upper bound, share the symbolic visit across all components
and evaluate each recurrence in its own width. No final visit or
successor follows the period.

The loop must have no exit edges and no nested cycles. Only total
integer operations and one reach_error site are admitted. No memory,
assumptions, fresh inputs, poison promises or other calls can interrupt
the prefix or change a later visit. A hit at the chosen visit therefore
either occurs on the concrete run or is preceded by a hit at the same
site. An unsatisfiable hit excludes every possible visit under the
entry guard. Explicit unwinds, induction steps and other properties
keep their previous handling.

The witness keeps the concrete prefix and the target. Branches from
the symbolic visit would incorrectly constrain the first visit, so
omit them. Earlier finite scalar summaries keep their existing witness
replay requirements.

## Validation

All four examples from #2752 reported FAILED at bound 1 at both widths.
The exitless counterexample went from 99999 to 100000 and gave the
target waypoint. The three finite examples still refused an unreplayed
scalar witness. A seeded variant preserved the input 3 in its witness
and proved the opposite parity unreachable.

All 64 runs of two 8-bit counters with different seeds and strides
agreed with enumerating the 256 visits, with 52 safe and 12 unsafe.
A 64-bit wrap to zero reached the target. In the signed test, ordinary
unrolling and the summary both reached the target with the default
modular arithmetic. With signed overflow instrumentation the summary
declined and the path stopped before the target.

The focused tests passed in all 12 runs. A broader selection of 1,025
tests had zero failures and 12 existing skips.

Follow-up issues: none.
