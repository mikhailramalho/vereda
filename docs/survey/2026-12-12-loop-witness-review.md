# Loop witness review for #1173

The initial global residue proposals now belong to unreach-call. The ordinary
assertion regression from #1157 again needs the checked inner loop through
bound five. A separate reachability fixture checks that an unbounded callee
trip count still permits a caller parity witness at bound one. The enclosing
shadow regression proposes that same kind of residue through a pointer. The
unused local hides the global at the annotation, so the witness must be empty.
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

Follow-up issues: Checked inner loop exit relations and declaration identity across linked translation units.
