# Nested rankings through private alloca cells (#1537)

The sv-benchmarks tasks termination-memory-alloca/b.18-alloca and b.14-alloca
are LP64 tasks that terminate. Main gave no verdict on either: the walk kept
growing until it ran out of memory. With this change both are proved TRUE,
each with a peak of about 40 MB.

## Why the existing proof missed the loops

The per-loop ranking (#1051, supporting invariants in #1056) takes only total
integer SSA. A load of an alloca cell is not an integer header phi, so the
original IR gives no ranking candidate for either inner countdown. Ranking an
outer loop directly is refused as well: the transition walker cuts inner loops
short, and accepting that transition would drop their effects.

The private-cell proof copy already promoted initialized entry allocas, but
then asked only SCEV, without the ranking callback, and SCEV does not bound
these outer loops. The peeled-loop cell route needs every memory access in a
loop to name one cell, and b.14 updates three. Allocas in an outer loop's body
were not promoted at all.

## Promoting a body alloca to one entry slot

Promotion now also takes allocas of constant size inside loop bodies. The
address may have only direct simple loads and stores and the inert
preservation marker, so it never escapes. A store of the access type must
dominate every load, and any smaller store must come before it and be fully
overwritten by it.

Such an alloca makes a new object on every execution, while the proof copy
gives it one slot in the entry block. This is sound because of dominance:
the initializing store dominates every read, and the alloca dominates the
store, so some path from the entry reaches the alloca without passing the
store. If a path from the alloca to a read also skipped the store, joining
the two would reach the read without the store, against dominance. So
between the latest execution of the alloca and any read, the initializer
runs: every read sees a value stored into the latest object, never one left
by an earlier one. No other code can see the objects, since the address
never escapes. Only the proof copy changes; the walker keeps the allocations
and their memory checks.

## Accesses past the object

LLVM's promotability test checks only that the loads and stores use the
address directly, not that an access fits in the object: in
`long *c = __builtin_alloca(1); *c = n;` the cell is accessed past its one
byte. Termination proofs assume the program has no undefined behaviour, out
of bounds accesses included, so promotion does not check this. A size check
was tried and dropped: it requires a constant allocation size, and so lost
three TRUE tasks whose counters live in an array allocated with a symbolic
length (count_down-alloca-2, count_up_alloca, count_up_and_down_alloca).

## Composing the proofs

On a separate copy, every innermost loop must first be bounded: by SCEV, by
the object-walk rule, or by the exact bitvector ranking query, as the final
visit would accept it. The first loop that fails ends the attempt. The SSA
counter stands for the value actually read from the promoted cell. For the
countdowns a positive counter drops by one on every continuing iteration, so
it cannot wrap, and the signed ranking has a finite lower bound. A path that
skips the decrement fails the query.

LLVM's induction simplification then computes the inner loops' exit values
and removes finite loops whose remaining work has no effect. Functions with
loops must be wholly in the total integer subset first; others are left
alone. Poison promises are stripped between passes, and the result must pass
the verifier with no undefined or poison operands. Trip counts clamped with
integer min and max intrinsics are lowered to compares and selects for the
ranking subset.

The ordinary termination audit and per-loop rankings then run again. Any
inner loop still present remains an obligation, and an outer loop that still
contains one gets no scalar ranking. For b.18, the inner effects drain one
positive counter to zero, so the sum of the two counters falls. For b.14, the
y counter ends nonpositive, below its positive value at the outer header. No
time, memory or unwind threshold picks a proof rule, and if this proof fails
all earlier routes remain.

The ranking callback now gets a flag to reset its cache when analyses are
rebuilt: after simplifying a function, its old dominance, loops and
transition data are invalid, so the function's identity alone is not enough.

## Tests

The positive tests cover a two-armed countdown, equal counters with a live
accumulated result, allocas inside the outer body, and an inner loop SCEV
counts. All are UNKNOWN on main and TRUE now. The negative tests must never
give TRUE: one omits the decrement on one path, one resets the outer counters
after draining them, and one stops the inner counter at INT_MAX so the
outer counter never falls.

Every new C test was compiled with clang's address and undefined behaviour
sanitizers and run with fixed inputs at optimization level zero, so C's
forward-progress rule does not remove the intended infinite loops. The
positive programs terminate cleanly; the negative programs loop with no
report until killed.

Follow-up issues: #1056 (supporting invariants and nested effects that induction simplification cannot remove).
