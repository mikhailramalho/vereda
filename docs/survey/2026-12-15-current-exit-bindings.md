# Current source bindings after calls and completed loops

Issue #1726 follows the naming work in #1173 and PR #1702. This change
implements an exact naming step for returned scalar snapshots and counters
of completed loops. It does not infer a callee contract from its body or
assume an inner loop's trip count.

## Reproduction and cause

In `witness_callee_exit_safe`, a parameter `n` is reassigned the result of
`result(n)`, then initializes a recurrence. The checked recurrence relates
`i`, `j`, and that result. Main proves safety by induction but exports no
invariant: the renderer requires every debug assignment to `n` in the whole
function to name the same SSA operand. The earlier parameter assignment
makes the current return value unnameable.

In `witness_inner_exit_safe`, a nondeterministic counter loop precedes a
second recurrence. The counter remains in C scope after the first loop.
LLVM leaves its debug assignment at the first header and introduces an
LCSSA exit phi whose incoming operands are all that same counter value.
The original renderer neither recognizes the copy nor accepts the changing
counter's assignment history. It exports four predicates, omitting the
relation that connects the two loops. This is also why the existing guarded
fixture loses two relations mentioning the completed first counter `i`.

## Exact binding analysis

For a dominating, non-header scalar operand, inspect every eligible plain
debug alias independently. Walk backwards from every predecessor of the
annotation's IR header. On each path, the most recent assignment to that
source declaration must name the operand. Stop that path at the assignment;
older assignments cannot affect its current value. A path that reaches
function entry without an assignment, an unknown or compound debug value,
a conflicting assignment, or an inlined assignment rejects the alias.
Mixed address or compound debug-location histories remain rejected even
when followed by a plain value record: memory can change those locations
without another debug assignment. Visited blocks terminate cycles. Every finite path from entry to the header
is covered, including paths through backedges. Later assignments after the
loop are irrelevant. No path feasibility assumption is used.

Normalize only phis with nonempty, identical incoming operands, following
copy chains with cycle detection. Undef and poison operands are not copy
identities, and killed debug locations cannot supply bindings. This is an SSA identity at every arrival,
not an inferred relation between different counter iterations. It lets the
LCSSA snapshot use the source declaration last assigned at the earlier
header. Nonuniform merges cannot borrow an incoming operand's name.

The annotation still uses the existing scope, shadow, integer type and
retained-bit checks. Header-phi naming retains its uniqueness rule. Candidate
entry and preservation obligations, feasible base visits and successful
induction remain necessary for export. Naming a snapshot supplies no new
program assumption and changes no safety or unwinding check.

## Validation

Both new safe fixtures have FAILED twins under the unreach-call property
at ILP32 and LP64. The callee twin changes the suffix accumulator; the
counter twin does the same after completing the recurrence. Its bound
allows that counterexample to reach the suffix. The safe examples gain one
relation each; their safety verdicts already held before this change.

The integration test compiles the exported expressions into their original
loop locations and evaluates every emitted predicate on every header visit,
including zero trips and final condition visits. It replays representative
inputs including unsigned boundary values. Every new C fixture is compiled
at both widths with Clang ASan and UBSan, with sanitizer recovery disabled.
The downloaded compiler lacks i386 sanitizer archives, so the 32-bit build
links the multilib ASan and UBSan runtimes. Native 64-bit executions agree
with the expected verdicts without diagnostics. Native 32-bit executions
are blocked by the sandbox's SIGSYS; QEMU i386 replays agree, also without
diagnostics. Native 32-bit execution therefore remains unverified here.
The CI test attempts native execution first and uses the existing suite's
QEMU fallback only for SIGSYS.

Renderer tests cover every supported integer width and signedness. They
accept an overwritten older binding and an assignment after the loop, and
reject a conflicting entry path, backedge overwrite, unknown value, missing
dominating alias, killed locations, mixed address/fragment histories and
nonuniform merge. The existing guarded witness replay
now declares the completed counter in its synthetic predicate function;
its reachable-state and invalid-state assertions remain in place.

The comparison uses the supplied main binary (banner revision `fea558c8`)
and the worktree frontend at revision `7f8bbd88`,
the first RUN flags of each fixture, both data models, and unreach-call
witness output. There are 30 fixtures, 60 model-specific tasks, listed below.
All 60 verdicts agree: 42 SUCCESSFUL and 18 FAILED. No answer was lost or
reversed. Witness entries increase from 112 to 120: one in each new safe
fixture and two in the guarded fixture, at both widths. The original bounded
and conditional callee examples keep their existing verdicts and witness
counts. No timing comparison was performed.

```
kinduction_nested_bounded_callee_safe
kinduction_nested_counter_callee_safe
kinduction_nested_counter_callee_outer_false
kinduction_nested_counter_callee_inner_false
kinduction_nested_bounded_callee_suffix_false
kinduction_nested_bounded_callee_inner_false
kinduction_nested_bounded_callee_early_false
kinduction_nested_bounded_callee_body_false
witness_counter_callee_safe
witness_snapshot_safe
witness_snapshot_false
witness_carried_safe
witness_carried_false
witness_guarded_safe
witness_for_scope_safe
witness_for_scope_false
witness_shadow_safe
witness_shadow_enclosing_safe
witness_recurrence_safe
witness_recurrence_false
witness_retired_safe
witness_retired_false
witness_residue_safe
witness_residue_false
witness_global_safe
witness_global_false
witness_callee_exit_safe
witness_callee_exit_false
witness_inner_exit_safe
witness_inner_exit_false
```

The vereda ctest label expands to 6,509 configurations. Both requested
halves reached the command cap; unfinished configurations were continued
within their halves. After infrastructure retries, 6,284 passed and 223 skipped.
The existing FUTURE `summary_count_accumulator` configurations at LP64 and
ILP32 remain unverified at the kill budgets while solving a nonlinear query;
the LP64 case was retried alone with the same outcome. No verdict was
reported for either. After the final location-history restriction, all 175
witness and renderer configurations were checked again in two halves:
172 passed, 3 skipped, zero failed. The final main comparison was also
repeated and kept all 60 verdicts and the same witness-entry totals.

## Remaining transition mechanism

The original surveys also describe a different missing piece. A void callee
that changes a global inside a loop has no named return snapshot. Its
inner relation may need the entry value of that global, the inner counter,
and the current global. For the two-increment example, the useful modular
relation is `value - entry_value == j`; the exit condition supplies `j == 2`.
A caller residue alone does not provide that inner relation to an external
witness validator. The conditional-increment example can need a weaker
residue relation because the counter and value updates are independent.

The next mechanism should represent an explicit per-invocation entry
snapshot, frame it against the actual memory object, and prove the relation
at inner entry and on every backedge before using it with each exit guard.
The caller must receive only relations projected from those checked exits,
including zero trips and early returns. Fixed-width modular arithmetic and
all memory writes must remain explicit. A ghost entry snapshot also needs a
witness syntax and annotation location that a validator can interpret; a
callee-local name cannot escape into a caller annotation. Counters declared
in a for initializer remain unavailable before the loop keyword. A separate
annotation point or a checked elimination into visible names is required.
This change supplies exact current names when such visible scalar values
already exist; it does not pretend to implement those missing contracts.

Follow-up issues: checked per-invocation callee entry and exit relations for mutable cells; validator-compatible entry snapshots and annotation points for for-initializer counters; declaration identity across linked translation units and aliasing (#1727).
