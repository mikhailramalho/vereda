# Transitive leaf orders for overflow checks (#1826, #368)

Main already answers the safe three-leaf case correctly, but requires SMT
reasoning. Its formula retains both unsigned borrow and signed subtraction
overflow when the necessary relation follows through another leaf. The
paired sign analysis from #1779 can only ask about its two operands; a
Boolean truth lookup cannot discover intermediate leaves.

The issue's illustrative subtraction has its operands reversed: a <= b <= c
proves that c - a cannot borrow. The expression a - c does borrow when a < c.
The safe fixture uses c - a; strict reachability also proves the opposite
subtraction's borrow rather than discarding it.

The new mechanism builds two directed graphs from Boolean facts in the
current persistent path snapshot. An edge records unsigned or signed <=,
with a strict bit for <. A negated strict comparison reverses to an inclusive
edge; a negated inclusive comparison reverses to a strict edge. Unsigned
borrow is unsigned <. True bitvector equality contributes inclusive edges
in both directions in both graphs. Disequality has no direction and adds
no edge. Only equal-width bitvector leaves participate.

Reachability composes inclusive orders along arbitrary finite paths. A path
is strict exactly when at least one edge is strict. The search visits each
(vertex, strictness) state at most once, so inclusive cycles terminate and a
later strict route is still considered. Two inclusive paths in opposite
directions imply equality; a strict path excludes equality. A comparison is
false when its reversed complementary order is reachable. Missing paths
leave the query undecided. These are implications in total signed or
unsigned order, with no arithmetic approximation and no solver-result or
time-based switch.

The graphs remain separate: signed order cannot extend an unsigned path.
The existing five-case paired analysis consumes their answers through its
Boolean truth callback. Thus agreement of composed strict signed and
unsigned orders establishes a shared sign half, and signed subtraction
within that half cannot overflow. Unsigned c - a cannot borrow when
unsigned a <= b <= c. The solver retains every unresolved check.

The encoder constructs the graphs lazily from the exact fact snapshot used
by its assumption cache. Changing or restoring that snapshot discards the
graphs. Joins use the existing intersection of Boolean facts, so an order
present on only one incoming branch does not become an unconditional edge.
No path-dependent result enters the global term cache. No facts or persistent
map layout changed.

## Verification

The C safe fixture checks unsigned subtraction through an inclusive chain
and signed subtraction through separate signed and unsigned chains. The
FAILED twin makes the second unsigned link conditional in each example,
with separate defined unsigned-borrow and signed-overflow witnesses. Both use reach_error under the unreach-call
property and both run at -m32 and -m64. Main and head agree on SUCCESSFUL and
FAILED respectively. Main retains bvusubo and bvssubo in the safe formula;
head reduces it to `(assert false)` at both widths. A Python regression
checks both safe folding and retention of both failing obligations, using
CMake-provided executable paths and subprocess timeouts.

The extended unit test independently enumerates all 64 assignments to three
two-bit leaves. For every pair among 36 directed unsigned, signed, equality
and borrow predicates, in both polarities, every conclusive graph answer
must hold on all satisfying assignments. Separate assertions require useful
transitivity, strictness propagation, inclusive-cycle equality, separation
of interpretations and invalidation on snapshot restoration. Integration
also tests unsigned chains at widths 1, 8, 32, 64 and 128. The existing
exhaustive three-bit paired-sign oracle still passes.

Both C fixtures run natively under ASan+UBSan at 64 bits: the safe inputs
exit zero and each failing witness reaches the error, with no sanitizer
diagnostic. On 60 runs of the new twins and the existing order, borrow,
path-fact and overflow tests, main and this change give the same verdicts
(19 SUCCESSFUL, 41 FAILED). `ctest -L vereda` passes.

The scope deliberately remains orders of leaves already present in path
facts. Affine offsets, relations between arithmetic expressions and
cross-interpretation propagation at intermediate vertices require richer
relational transfer rules. Their checks continue to reach the solver.

Follow-up issues: #1871.
