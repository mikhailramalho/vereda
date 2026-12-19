# Keep the original lasso search available

The review of #2270 found a lost witness. An input can repeatedly
select a call that sets two globals. Skipping that call on the first
iteration returns from main. At a0ae69a the dispatch search cut out
the call and displaced the original search. A heap candidate could
also displace that search, even if the promotion budget excluded its
allocation.

Record each applicable search separately. Try the original restriction
first, with calls and the original heap, then heap promotion, then
call restriction. Each attempt loads fresh IR, checks the prefix and
the cycle, and discards its solver state before the next attempt. The
existing limits still apply to each search. Overlapping candidates can
require extra IR loads when the first search finds no cycle.

Direct cell accesses are normalized to index zero only after the
entire object passes validation. The scalar helper rule applies to
every recurrent audit. A variadic definition may ignore trailing
integer arguments. Operations that consume them still fail that audit.

## Checks

At bound 32 with k-induction on ILP32 and LP64, both the review
program and a variant with a sixteen-cell heap allocation changed
from UNKNOWN to FALSE_TERMINATION with a repeated header. The heap
variant uses only cell zero and has a separate unreachable edge to
exercise the original path restriction. Limiting initialization to
one call and counting down gave TRUE at both widths. A countdown
that reads its decrement with va_arg also gave TRUE at both widths.

Repeating the [399-task comparison](2026-12-19-dispatch-and-cell-cycles.md)
at bound four matched the verdict and witness presence of a0ae69a
on every task, including 156 of 165 nonterminating drivers with
witnesses. The remaining coverage gaps are unchanged.

Follow-up issues: #2246
