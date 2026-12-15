# Exact pointer witnesses and the body-reset boundary (#1829)

This follows #1788 and is part of #1176. The missing pointer annotations
and the missing reset annotations have different causes. Checked exact
pointer sets already exist in the induction domain, but the C renderer
accepted only integer ranges. A reset predicate can instead describe a
state inside the body that does not hold at the loop keyword. This change
exports the former and gives a separate design for the latter.

## Export checked pointer sets

Render an exact address set as a disjunction of object-pointer equalities.
The first useful domain covers a named header pointer phi or scalar global
pointer slot, null, named static objects, and constant byte offsets into
those objects. Use the same lexical visibility, shadowing, declaration,
current-value and type checks as integer export. Require a source object
pointer of the target width, rather than interpreting an integer or a
function pointer as an object pointer. Decline a global slot with a phi
store sunk to the header, where the memory snapshot may lag the C variable.

Each address must have a complete source spelling. For a nonzero offset,
cast the address of the whole named object to unsigned char pointer and
add the byte offset. The source debug extent must equal the IR allocation
extent; reject negative offsets and offsets beyond that extent. Exactly
one past is permitted. No integer address cast, pointer subtraction,
relational pointer comparison or dereference is introduced. Both ILP32
and LP64 use the data layout's pointer width. Constant GEP accumulation uses
the separate pointer index width, also tested with 64-bit pointers and
32-bit indices.

Reject an entire set if even one target is unavailable. In particular,
never silently export a smaller disjunction. Object-only membership is
also rejected: a proven object identity does not prove a particular
offset. Stack targets, heap sites, aggregate pointer slots and erased
source names remain outside this first export domain.

No proposal generator, induction hypothesis, candidate elimination,
solver obligation or program verdict changes. The driver still requires
initiation, preservation and a reachable retained base arrival before
calling the renderer. The new expressions are independently checked
source representations of already retained candidates, not additional
assumptions about the program.

## Reproduction and regressions

The new safe fixture cycles a pointer among an interior array address,
a separate object and null, and saves the previous pointer in a global
slot through a helper. Main proves both exact sets at bound one while
emitting an empty witness. This change emits one annotation for the phi
and one for the slot at both widths. The FAILED twin selects a third
object instead. Both binaries find that error at both widths; no
correctness annotations replace its violation witness.

A native harness inserts the emitted expressions before every loop
condition, including zero-trip and exit visits, and runs all 4096 finite
choice streams of twelve bits. It separately rejects a foreign cursor
and a foreign slot. The twin uses a fixed stream that selects the wrong
object and reaches the error stub. Clang ASan plus UBSan agrees with
SUCCESSFUL and FAILED at both widths. The host refuses the ILP32 syscall
ABI with SIGSYS, so qemu-i386 executes the same sanitized 32-bit binaries;
LP64 runs directly. This is not a direct-host ILP32 execution result.

The renderer unit harness also executes the complete finite membership
truth table for base, interior, one-past, separate-object and null targets.
It rejects object-only sets, incomplete names, negative and out-of-object
offsets, function targets, an integer source binding, a function-pointer
binding, an out-of-scope declaration and a missing debug binding. Existing
integer predicate truth tables continue to run in both data models. The
complete generated predicate program also passes ASan plus UBSan at both
widths, with the same ILP32 emulator fallback.

## Body-reset investigation and design

The existing kinduction_lock_reset_safe fixture is the relevant minimal
example. A request sets locked to one. The next header can still hold
one, although the next body resets locked before its conditional check.
Deleting that reset is the FAILED twin. Main and this change preserve
SUCCESSFUL and FAILED respectively in both data models. Sanitized
executions with a request followed by no request independently confirm
both results. The reset's value is folded away from the prepared loop;
observing header integer hulls cannot recover a predicate at that check.

A proposed header annotation locked == 0 would be false on the second
visit of the safe program. On the original lock tasks, an initial header
read can even read uninitialized source storage. A body comparison and
its inverse are therefore correctly refuted or unavailable as header
claims. Enlarging the observed domain does not address this cause, and
moving the predicate to the header would make the witness false.

The next mechanism should check source-location predicates:

1. Preserve a side module before folding, with a marker immediately before
   a uniquely identified source statement after the reset. Preserve the
   source scope, declaration identities, exact widths and initializedness.
   Reject a macro expansion, inlining ambiguity or debug fragment until
   there is an exact mapping. A line number alone is insufficient.
2. Import a pure predicate over values at that marker. Evaluate it against
   the original program state on every incoming edge at that location.
   A memory operand must use the current byte state, including all aliases,
   intervening calls, partial stores and object lifetimes. A value from the
   loop header is not a substitute for the post-reset value.
3. Prove its base obligations for every reached invocation and its step
   obligations for every visit from an arbitrary inductive loop state.
   It must hold on every path that reaches the marker, including paths
   bypassing a conditional reset. An unknown query exports nothing.
   Never use the proposed location fact to discharge its own obligations.
4. Retain the discharged proof evidence independently of optimized IR
   value pointers, map it to the surviving source statement, and emit a
   location_invariant only after the ordinary program proof succeeds.
   Extend the writer and independently validate the schema and insertion
   semantics. The current writer intentionally accepts only loop keywords.
5. Test initialized and uninitialized entry state, conditional resets,
   alias and callee clobbers, skipped checks, nested loops, zero-trip paths,
   and the missing-reset twin. Each twin must retain its error.

This is a separate location-proof mechanism, rather than another integer
header candidate producer. It is deferred explicitly; this change's
smallest useful implementation is checked exact pointer export.

## Bounded comparison and suite validation

Compare the supplied main binary with this build on thirty relevant C
fixtures in both data models: sixty configurations, each with unreach-call,
k-induction and maximum bound four. Include the new pointer twins, reset
twins, pointer links and object sets, observed intervals and parity,
source snapshots, carried relations, globals, and scope cases. Both builds
give 34 SUCCESSFUL and 26 FAILED, with no changed verdict, wrong answer
against the definite fixture expectations, lost answer, timeout or error.
Eight configurations gain annotations: the new safe fixture gains two;
kinduction_pointer_links_safe and kinduction_pointer_links_unknown gain
one; kinduction_pointer_links_private_safe gains one in addition to its
existing integer annotation. Each gain occurs at both widths. No existing
annotation count decreases. This comparison evaluates answers and witness
content, not performance.

Run the vereda CTest label in its odd/even halves at concurrency six and
resume only interrupted names. Across 6,505 unique tests, 6,280 pass,
225 skip and none fail. All skips are declared FUTURE (221) or KNOWNBUG
(4); no CORE test skips. The two FUTURE summary_count_accumulator runs
are rerun individually and reach their unchanged 300-second limit.
Their expected verdicts remain unverified. The final focused six-test
run passes after the pointer index-width correction.

Follow-up issues: checked body-location predicates after resets; exact source naming for stack and heap pointer targets and aggregate pointer slots; source predicates for object-only membership.
