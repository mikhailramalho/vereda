# Loop witness review for #1173

The initial candidate pass proposes global residues for every property.
In kinduction_nested_counter_callee_safe the #1157 assertion tests parity on
a function parameter. This preserves the same unsigned remainder check while
keeping the direct global load out of the mask expression. A left shift by
31 followed by a zero comparison would also test parity, but LLVM 23
rewrites it to a low-bit mask. The parameter version matches the original
proof path through checked inner-loop unrolling at bound five.

In witness_counter_callee_safe the caller tests the global directly and
exports the parity invariant at bound one. The inner loop's trip count
depends on the caller's counter. The enclosing shadow regression reads a
global through a pointer. The unused local hides that global at the
annotation, so the witness must be empty.
A declaration inside the loop body continues to permit the outer name.

Both sequential and parallel induction now request the same C declaration
evidence. The frontend waits for a child to finish the listing before starting
the verifier. The child streams Clang 23's JSON a top-level declaration at a
time. Filtering by name would lose intervening declarations, and discarding
function bodies would lose local shadowing and loop information. Each object
is decoded in full. Unexpected framing, parse errors or a failed subprocess
leave the extra declaration evidence unavailable.

On the 6,829,163-byte LDV i915 input, the old and new lists matched byte for
byte. Peak frontend RSS fell from 2,969 to 17 MiB and the largest child peak
was 95 MiB. These figures concern declaration extraction alone. A single
large function can still require substantial memory. The parallel snapshot
test previously had no entry and now emits the same relation as sequential
induction for both ILP32 and LP64.

Follow-up issues: #1726 (callee exit relations and inner loop counters), #1727 (declaration identity across linked units and aliasing).
