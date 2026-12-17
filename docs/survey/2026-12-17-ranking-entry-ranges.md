# Disjunctive integer ranges at inner loop entry (#1714)

The sign analysis loses correlations between enclosing phis. For example,
two values can swap and a Boolean phi can alternate which one to select.
Each value can be zero, yet the selected step can always be one.

Compute an inductive cover of the entries to each block in the containing
function. A work item holds simultaneous modular ranges. Start at function
entry with arbitrary arguments. A missing value means its full range.
Transfer arithmetic at the IR width, ignoring poison flags. Nondeterministic
calls give full ranges and assumptions may be ignored. Use comparison
regions on both branch edges and both select arms. A successor reads all
phi operands from the same predecessor snapshot, including on a self edge.
Keep different snapshots separate at joins, so alternate visits can have
different relations. A previously processed identical snapshot already
covers all its successors.

Only track the backward dependencies of the inner loop's stable scalar
inputs. Forget all definitions within that loop and follow every possible
exit. Thus a finite visit of any length is covered, independently of the
rank under test. Irrelevant counters also disappear, so the number of
outer iterations need not be bounded. The audit admits total integer
operations and shifts with in-range constant counts. Functions over 128
instructions or searches exceeding 1024 block visits drop the whole proof.
These are cost limits. Using a partial result could miss a later zero step.

After closure, project the disjunction at the target header onto the same
dominating outside inputs as the sign proof. Unsigned modular distance from
the lower endpoint encodes a half-open range even when it wraps. The usual
ranking query checks descent under that invariant. The new unit controls
exercise a simultaneous swap with the select both outside and inside the
loop. A stale Boolean choice admits a zero step on the second visit in
each negative control.

## Measurements

Compared all 324 ranking_* configurations against 1ee3c4ce3 in Release
with LLVM 23.1.6 and both C model libraries. SUCCESSFUL rose from 144 to
150, UNKNOWN fell from 104 to 98 and FAILED stayed at 76. Only the bounded
decrement, modular doubling with reset and xor controls changed, on both
ILP32 and LP64 at their existing bound of four. The nonterminating twins
retain UNKNOWN. Witness search for these twins is tracked separately.

Follow-up issues: #1865.
