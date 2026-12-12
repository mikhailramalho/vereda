# Proving a shared loop at each call path

The example in #1134 has changed since the issue was filed. On the
main binary, both widths of `interval_calls_contexts_safe.c` already prove at
bound 1. The inliner from #1475 gives each direct call a separate header.
It deliberately leaves wrappers without loops intact. In
`kinduction_call_paths_safe.c`, three calls through a wrapper still share
one header and main refuses the step.

## Selecting an invocation

Collect incoming direct calls during the existing discovery of sequential
loops. A call inside a loop belongs to the inner-loop audit. For an outer
header, follow the first incoming call from its function back to the program
entry. If every function along that path has just one incoming call, there is
only one invocation. Otherwise, enumerate the paths by advancing one incoming
edge at a time and completing the remaining caller chain with first edges.
The first edges form a discovery tree. The walk still refuses recursion and
unresolved calls. It also refuses a loop used both inside another loop and as
a sequential target.

After that audit every invocation outside loops has a unique sequence of
call instructions. No instruction in that sequence can execute twice in its
frame without a cycle. Matching the whole sequence distinguishes two calls
that share their innermost instruction. This gives the same proof obligations
as expanding the acyclic calls into a tree, while preserving the actual frames
and keeping only one invocation's solver live per repeated header. The number
of paths can still be exponential in wrapper depth.

## Why the steps compose

Each path starts a fresh sequential walk. Earlier loop exits use the existing
arbitrary-iteration transition with the current candidates. The selected
invocation checks the first k iterations from its own arrival, then proves the
arbitrary-header step. The walk stops paths at later outer loops. Thus the
proof for the first invocation needs no later one, and each following proof
may use the invariants already established on the way to it. The order used
to enumerate paths need not be execution order.

Every invocation must discharge its obligations at the same depth with the
same candidate list. A list change restarts the shared header from its first
path and propagates through the existing sequential proof. The dependency
set includes every header read on any path, so changing a hypothesis used
only by an early path invalidates the result too. A shared header cannot
retire on evidence that one call finished. Only the reachable base walk
can report a program failure.

## Preserving base progress and property reports

The fixed-trip reduction regression previously avoided the step because
the inliner kept those calls separate. For programs with repeated entries,
when the current cut has an unsaturated SCEV bound reachable within the
configured base bounds, advance the base before trying the step. This is
only a scheduling decision. The base still discharges the cut, and an open
cut without such a bound still gets a step.

A successful proof can precede a concrete visit to a later property. In
multi-property mode the base and step walks collect program assertions by
the same source keys the walker uses to merge their checks. The table keeps
no solver terms and is printed only after the whole proof succeeds. Candidate
and unwinding obligations stay internal. A failed base walk still uses its
own solver statuses.

## Regression evidence

At both widths, the wrapper regression now proves at bound 1. The new
`kinduction_shared_header` twins have two calls to a function that itself
calls the same wrapper twice. Main gives UNKNOWN for the safe twin and
FAILED for the unsafe one. With path selection the safe twin discharges
four obligations at bound 1. In the unsafe twin the first three hold, but
the fourth is inconclusive at bounds 1 and 2. The base walk reaches the
error at bound 4, preserving the failure. Both interval-context tests
retain their verdicts at both widths. The constant-call reduction still
finishes by complete unwinding at bound 65. The division example now
proves at bound 1 and still reports a single passing division check.

Follow-up issues: #1729 (loops called both inside and outside another loop, repeated wrappers with exponentially many paths, and the step skipped when the base has a large finite bound).
