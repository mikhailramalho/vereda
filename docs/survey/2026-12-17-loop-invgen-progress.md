# Progress and reachable cycles on loop-invgen

The nine tasks in #1615 cover several different obligations. At 795a27291
the three unreach-call proofs already succeed. The no-overflow proof for
half_2 again runs out of time. Its step gets deferred because division by
two is abstracted and a negative power-of-two scale falls outside the
early arithmetic class. Keep single-bit divisors exact and let the early
step try those operations and negated shifts. The candidate retry then
proves the property at bound one.

## Termination

The scalar walk already collects only acyclic dominating branch edges.
These constrain every visit, including visits inside an enclosing loop.
The whole-function integer audit can admit inspected integer helpers with
external abort or libc assertion exits, constant in-range shifts, signed
division by a nonzero constant other than minus one and zero-argument
integer nondeterminism declared without a C prototype. An unused pointer
argument permits the scalar walk alone, keeping argc arbitrary.

A comparison against a loop-invariant value suggests a modular distance
for the counter or for the counter plus a literal offset. The solver must
show that the distance strictly decreases as an unsigned bit vector on
every continuing transition. A comparison inside a conditional branch
does not become a hypothesis. An optional second increment succeeds when
it cannot skip the target. A constant even increment can still use the
existing residue proof. Each nested loop needs its own proof.

Repeated-state checking compares visits to each top-level header in
one function activation. A completed child execution is part of the
outer transition. An inner header may have different live-ins across
entries, so it cannot reuse snapshots this way. The checked-arithmetic
copy can merge intrinsic results through a phi before extracting a
field when all incoming values are audited overflow intrinsics.

For SpamAssassin-loop the checked trace has bufsize zero, len 1073741824
and limit minus four. The inner loop is disabled and the outer loop
repeats with i zero. For string_concat-noarr the second counter reaches
100 and the self-loop repeats. Both reports give a trace. Vereda still
does not emit a YAML violation witness for termination.

## Measurement

All 64 loop-invgen YAML properties with an expected verdict ran at
`-m32 --incremental-bmc --k-induction` with their property files,
six concurrent processes and a 60-second wall limit including compilation.
The baseline was 795a27291. Wall times on the shared host are
indicative only. Every definitive verdict matched its YAML.

| Task | Property | Baseline seconds | Result | Seconds |
| --- | --- | ---: | --- | ---: |
| SpamAssassin-loop | termination | timeout | FAILED | 0.52 |
| apache-get-tag.i.v+nlh-reducer | unreach-call | 13.44 | SUCCESSFUL | 12.64 |
| apache-get-tag | termination | timeout | SUCCESSFUL | 1.41 |
| half_2 | no-overflow | timeout | SUCCESSFUL | 0.72 |
| half_2 | termination | timeout | SUCCESSFUL | 0.51 |
| heapsort | termination | timeout | SUCCESSFUL | 0.62 |
| heapsort | unreach-call | 9.82 | SUCCESSFUL | 25.86 |
| nest-if3 | unreach-call | 4.41 | SUCCESSFUL | 8.67 |
| string_concat-noarr | termination | timeout | FAILED | 1.52 |
| NetBSD_loop | termination | timeout | SUCCESSFUL | 0.42 |

The totals changed from 52 SUCCESSFUL, one FAILED and 11 timeouts to
57 SUCCESSFUL, three FAILED and four timeouts. Both revisions timed out
on unreach-call for nested6, apache-get-tag.i.p+sep-reducer,
SpamAssassin-loop and SpamAssassin-loop.i.v+cfa-reducer.

Follow-up issues: #1179, #1993.
