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

Clang 21 builds of both C fixtures use ASan and UBSan with recovery disabled.
The 64-bit binaries run natively: the safe inputs (ordinary and sign/unsigned
boundaries) exit zero; each failing witness exits 42 through reach_error,
with no sanitizer diagnostic. Native execution of each 32-bit binary is
blocked by the sandbox with SIGSYS. The same i386 sanitizer binaries run
under emulation and give the expected safe and failing outcomes, including
boundary controls. Native 32-bit validation therefore remains unverified.

The comparison sample contains 60 runs selected from the new twins and the
existing relational-order, unsigned-borrow, path-fact, range and overflow
induction regressions. Each uses its RUN flags and expected verdict, with
formula dumping disabled. Both main and head give 19 SUCCESSFUL and 41
FAILED: zero wrong answers and zero lost answers. The sample takes C files in tests/vereda with prefixes transitive_order,
relational_, unsigned_borrow, path_facts, ite_range_overflow,
overflow_quotient, narrow_overflow and property_overflow. Put transitive_order
first, then sort by filename; retain explicit SUCCESSFUL or FAILED
expectations outside KNOWNBUG/FUTURE modes, expand RUN lines in source order,
and take the first 60 runs. The exact manifest and per-run outputs remain
in the worktree scratch directory. No performance measurements were made.

Both requested CTest label halves ran with six workers and the 295-second
outer limit, then resumed their unfinished names. All 6,505 entries are
accounted for: 6,280 passed, 225 skipped, zero failures. The odd half has
3,141 passed and 112 skipped; the even half has 3,139 passed and 113 skipped.
Every skipped entry is marked FUTURE or KNOWNBUG. The two width variants
of the existing FUTURE summary_count_accumulator test were run alone with
their unchanged 300-second harness timeout and were skipped on that timeout.
No verdict was established for those two cases.

An initial even-half invocation mistakenly capped the CTest parent, so the
existing guarded_witness native ASan subprocess could not reserve shadow
memory. Repeating it with the native sanitizer exemption passed. The final
counts use that corrected result.

The scope deliberately remains orders of leaves already present in path
facts. Affine offsets, relations between arithmetic expressions and
cross-interpretation propagation at intermediate vertices require richer
relational transfer rules. Their checks continue to reach the solver.

Follow-up issues: affine-offset order composition; cross-interpretation propagation through intermediate leaves; native 32-bit sanitizer validation in an environment allowing i386 execution.
