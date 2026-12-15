# Affine header hulls and written regions (#1812)

This is an investigation and design deliverable under the issue's explicit
large-mechanism exception. No verifier implementation or check is changed.
The requested generalization requires an affine domain, persistent region
facts, and a generalization of local snapshot obligations. Extending the
constant-fill matcher alone would leave the same missing mechanism behind.

## Reproduction and existing mechanisms

The checkout and supplied main binary are both revision 7f8bbd88a. The local
draft branch work/1736 is revision 798b4894b. Its survey describes #1809's
checked constant-fill reductions; its code and two regression controls were
inspected without merging the branch. The branch contains other historical
differences, so importing its complete files would revert unrelated work.

The sample consists of array-fpi/s4if, s5if, res2o and
array-crafted/zero_sum_const1 from the locally available SV-Benchmarks tree.
Each returns UNKNOWN with both binaries, on ILP32 and LP64, using
incremental BMC, k-induction, max-k-step 1, and unreach-call. These are
bounded proof-gap reproductions, not measurements of default-run exhaustion.
No default-run timeout or out-of-memory claim was independently reproduced.

The prepared-program analysis has three relevant pieces:

* `analysis/path_equalities.cpp` computes a kernel of per-path constant phi
  deltas. It requires flat loops and same-width updates of the form
  x' = x + constant. It does not compute an affine hull of reachable states,
  interpret array loads, or carry fixed memory cells as dimensions. Its
  bounded enumeration and coefficient/proposal limits are existing policy,
  not a suitable foundation for the exact new analysis requested here.
* `analysis/octagons.cpp` has a CFG worklist, simultaneous phi projection,
  direct scalar-cell tracking, call handling, and wrapped arithmetic. Its
  projections x+y and x-y cannot represent sum-4*i. Its private cell
  recognizer also requires direct scalar loads/stores; the one-element
  array accumulator in s4if is not that representation.
* `walker::writtenPrefix` already supports a constant nonnegative lower
  endpoint, an arbitrary cursor, and pointwise data/frame obligations.
  In particular, starting at one does not require removing a zero-start
  restriction from this check. The proposal builder currently excludes
  nested writers and requires a sole header phi and sole store. The
  checked lambda exists in a walk's memory state; there is no analysis API
  exposing persistent written-region/value facts to affine inference.

The draft adds `Candidate::Reduction {index, sum, delta}` and a local
`reduction()` callback. It evaluates sum-delta*resize(index) at the actual
entry, assumes equality to that snapshot at the havoced header, and calls
`claimCandidate` at entry and on the real back edges. The read uses each
arrival's facts and memory context. That proof structure should be reused.
It currently allows one entry arrival, one accumulator, and one reduction
proposal per scan. These are representational limitations, not proof rules
to weaken. Its syntactic fill map is not a persistent memory analysis.

## Proposed affine domain

Add a separate analysis module with an affine subspace over rational
coordinates, represented by an anchor and a canonical basis of directions.
Use arbitrary-precision integer arithmetic and fraction-free elimination;
the exact APInt arithmetic helpers in path_equalities are a starting point,
but division there is field elimination, not division modulo a bit width.
Bottom denotes no states. Top has all coordinate directions. Join is the
span of both direction bases and the difference between anchors. Equality
extraction is the nullspace of the direction basis, with constants supplied
by the anchor. Never bound coefficients, rows, iterations or elapsed time.

At each block, maintain a deterministic coordinate order for live integer
SSA values, fixed cells and immutable entry parameters. Assign an affine
expression by an exact affine map. Forget the old coordinate on assignment;
nondeterministic and unsupported results receive an independent direction,
preserving relations among the remaining coordinates. Phi assignments on
an edge are simultaneous, with temporaries, so a swap does not become two
sequential assignments. Merge every predecessor; handle selects by joining
both transfers. Join at loop heads to a fixed point, including nested heads.
For a fixed coordinate universe each strict ascending change increases
dimension, so no widening or time switch is needed. Project dead SSA
temporaries to keep that universe finite. This handles two-path updates by
joining their images, rather than requiring a common syntactic delta.

LLVM integer operations are bit vectors, whereas Karr's original arithmetic
is over a field. Do not silently equate those semantics. An exact conservative
initial transfer can use affine integer operations when operand ranges prove
no wrap, and forget the result otherwise. A later extension can split wrap
regions exactly or use a modular affine module; the ring of residues modulo
2^w is not a field and ordinary Gaussian pivot division is invalid there.
For the initial targets, interval bounds on counters and sums justify the
integer lifts. Treat truncation and sign/zero extension explicitly; a 32-bit
cursor and 64-bit cell need a common lifted coordinate with a justified
conversion. A wrap or unsupported cast must lose precision, never a path.

Normalize eligible fixed cells to (allocation/global identity, constant byte
offset, load type). This includes a one-element integer array. Strong-update
only a uniquely identified full cell. On overlapping writes, lifetime end,
free, or calls with possible effects, forget affected dimensions; an unknown
alias forgets every cell it could touch. Do not equate two pointers merely
because their GEP syntax matches. Candidate evaluation must use the same
cell identity/type and each arrival's memory state, after havoc.

## Written regions and load substitution

Represent a region by object identity, element type/stride, lower endpoint,
exclusive upper endpoint, value expression, and proof provenance. A constant
fill supplies a relation over [lo,cursor), with data outside that interval
framed against its entry memory. At loop exit the checked counter/exit
relations yield [lo,bound). Neither bound nor lower endpoint must be a
literal. A read can become the region's value in affine transfer only when
its complete byte range is inside the region and the object/type match.
Retain the read and every enabled access/overflow/uninitialized check in the
actual verifier walk.

Facts from a proposed prefix are conditional on that candidate's successful
entry/preservation obligations. Either consume already established region
facts, or retain explicit dependencies and rebuild all dependent steps when
a prefix is rejected. Never treat a proposed fill as a proven memory fact
just because its store dominates the scan. At a join, retain only region
facts justified on every feasible incoming edge, or carry guarded facts with
their guards. Infeasible edges require proof before being omitted.

An exact later write at j splits a constant region into [lo,j), {j}, and
(j,hi), with the middle value updated. A write of the same value preserves
the original region. If position or alias cannot be established, drop the
overlapping region fact. When the scan crosses a singleton overwrite its
piecewise transfer must preserve the correction; sum-4*i alone will fail.
For the later-write control, a suitable relation is
sum = 7 + 4*i + 3*seen, where seen records whether index zero has been read.
This may instead be represented by guarded affine states before and after
that read. A single unconditional hull can lose the desired relation when
those states join. Thus ordinary Karr alone does not guarantee coverage of
arbitrary later writes: exact region partitioning and guarded control state
are a separate required part of the design.

Nested scans must instantiate region and snapshot parameters anew for each
outer transition. Do not reuse a term anchored in a previous execution of
the inner loop. For the outer-loop control the useful inner relation is
sum-4*i = entry_sum; the outer relation is sum-4*n*round = 7. The latter is
bilinear if n and round are both varying coordinates. Parameterized inner
summaries or symbolic coefficients over immutable n are needed to obtain
that outer relation; a rational affine hull of all three variables cannot
express it. The fixed three-round control also admits exact finite outer
execution. This is another reason not to claim general nested-loop coverage
from a small Karr implementation.

## Candidate and walker integration

Generalize the draft's local reduction record to a vector of typed scalar
and cell coordinates with integer coefficients. Anchor each equality at
the actual entry, with immutable parameters carried explicitly. Multiple
entry arrivals need separate guarded snapshots or a proved merged relation;
selecting one entry would strengthen the hypothesis incorrectly.

Reuse `reduction()`'s proof protocol: check the actual entries before
assuming any new equality, assume at the arbitrary header, then check every
real back-edge arrival. Ordinary `Candidate::terms` already encodes modular
linear equalities, but cannot name typed offset cells or general local
snapshots. Extend that representation and its evaluability checks together.
Use `claimCandidate`'s stable candidate identity and accumulated violation
guards. Keep checks independent of assumed iteration property filtering.
Cover both `induct()` and the sequential transition path. Candidate
retirement/checkpoint replay must retain the full dependency set and must
not export a local snapshot as an unconditional witness invariant.

Proposals obtained by rational inference still need the original bit-vector
entry and preservation checks. Clear denominators before encoding; never
divide by an even residue to simplify a checked modular relation. A failed
or unknown obligation discards the candidate and its dependent proof attempt.
No inference result authorizes replacing an instruction in the actual walk.

For s4if and s5if, checked constant regions make the nonlinear alternative
unreachable, leaving sum-c*i = entry_sum with c equal to four or five.
For res2o, each scan needs its own anchor so the second and third scans
inherit the preceding total; resetting that anchor to zero would be wrong.
For zero_sum_const1, the subtraction scan needs sum+i = entry_sum and the
same proved bound as the addition scan. Its long-width differences between
ILP32 and LP64 must go through the typed conversion rules above.

## Regression deliverable and validation

Twelve C tests add safe/FAILED pairs for nonzero fill start, nondeterministic
bound, later write, nested scan, two-path update, and the draft's original
conditional reduction. The draft pair preserves the original program bodies;
its implementation-specific diagnostic expectations are omitted because the
implementation is absent. The five new FAILED twins alter the final expected
value only after length five. The draft FAILED twin alters the update at
index four. All use the unreach-call property and defined reach_error bodies.
Each has ILP32 and LP64 RUN lines. Five safe controls remain FUTURE until the
general mechanism is implemented; the two-path safe control already proves
at bound nine and is CORE. No assertion is weakened to make a control pass.

The 16-task comparison (four named tasks and twelve controls) used both data
models and both binaries: all 64 verdicts agree between main and the rebuilt
tree, with no wrong or lost answer observed. The draft and four other safe
controls are UNKNOWN at bound nine; the two-path control completes unwinding
there. All six FAILED controls fail in both data models.

Clang 21 ASan+UBSan executions cover every admissible length of each control
on LP64: 298 executions, all matching the expected outcome without sanitizer
diagnostics. The LLVM 23 install lacks an i386 ASan runtime. Clang 21 links
all ILP32 sanitizer controls, but the sandbox kills every attempted native
ILP32 execution with SIGSYS. An unsanitized return-zero ILP32 program fails
the same way; ILP32 native behavior remains unverified.

Detailed before/after verdicts, native sanitizer evidence and the two ctest
half-run results are recorded in the uncommitted REPORT.md review artifact.
Each 295-second ctest half completed 3261 of 3262 cases before its cutoff.
The first had 3143 passes, 117 skips and one native ASan failure caused by
an incorrectly applied parent address-space cap; that test passed when
rerun without the cap. The second had 3145 passes, 116 skips and no failures.
Both left a summary_count_accumulator configuration pending. All 24 new
configurations completed, with 14 passes and 10 expected FUTURE skips.
The full suite is therefore not claimed passing. No performance claims are made.
The implementation work spans the domain, typed cell coordinates, region
provenance/partitioning and nested summaries; it is a larger mechanism than
one bounded matcher change and exceeds this task's roughly 600-line stop rule.

Follow-up issues: #1812 remains open for affine hull inference, typed fixed-cell and written-region integration, guarded overwrite handling and nested parameterized summaries; #1783 tracks the parent verification work.
