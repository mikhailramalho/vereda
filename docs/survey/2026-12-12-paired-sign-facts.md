# Signed and unsigned order on the same pair (#368)

The supplied main binary already emits `(assert false)` for the original
`assume(v <= u)` unsigned borrow example at both widths. The December 5
borrow work and December 7 order work reuse Boolean path facts. A gap
remained when two comparisons use different interpretations of the same
bits. Main kept both signed overflow predicates and an equality in the
new safe fixture, even though the assumptions rule out all three.

## Pair analysis

For two bitvector leaves, the possible combinations of signed and unsigned
order form a five-element set. Changing interpretation preserves order
within each sign half and swaps the two halves.

| First operand relative to second | Signed | Unsigned |
| --- | --- | --- |
| Equal | = | = |
| Same sign, smaller | < | < |
| Same sign, larger | > | > |
| Only first negative | < | > |
| Only second negative | > | < |

Intersect this set with each known predicate's rows, or their complement
for a false predicate. Unsigned borrow selects exactly the unsigned
less-than rows. Test both orientations. Equality and comparisons fold when
all surviving rows agree. In particular a single strict order excludes
equality in both interpretations, but it cannot alone establish the other
interpretation's direction.

For width w, put H = 2^(w-1). Each sign half spans H consecutive values,
so subtracting two values in the same half yields a result between
1-H and H-1. Adding values from opposite halves yields a result between
-H and H-2. Both intervals fit. These implications work in either operand
order. Two reversed inclusive comparisons still admit equality, so they
cannot establish opposite signs. When signs alone leave overflow open,
the existing range analysis and ultimately the solver retain the check.

The set lives inside one decision. The existing truth callback reads the
current path snapshot, including its normal join and restoration rules.
Each lookup spends the shared decision budget. Missing facts can only
leave extra rows, and an empty intersection gives no new answer. There
is no path-dependent entry in the global term cache.

## Verification

The unit test enumerates all 64 assignments of two three-bit operands
and records a bit per assignment for each query. It checks each satisfiable
pair of facts, including both polarities and repeated facts, against those
sets. Mixed results must stay undecided. The C fixtures use checked
arithmetic so the failing boundary inputs also have defined behavior.

At both widths the safe query now reduces to `(assert false)`. The twin
retains both failures, including the minimum signed value minus one and
one plus the maximum signed value. Clang 21 ASan and UBSan runs agreed
with these outcomes. The sandbox blocked native i386 execution, so the
32-bit binaries ran under qemu-i386. The 64-bit binaries ran directly.
Leak detection was disabled for the sandbox.

All 60 verdict comparisons with main agreed (24 successful, 36 failed).
The sample covered borrow, relational order, path facts, ranges and
overflow checks. Formula-only fixtures ran without the dump flag for
this comparison.

The two label halves exceeded the outer timeout and were resumed by
test name. All 5,455 entries were accounted for. Eight were marked
KNOWNBUG or FUTURE. After isolated retries, all remaining checks passed,
including the configuration script run directly beyond its CTest timeout.

Follow-up issues: Relations through a third leaf and unsigned addition guarded by a complemented operand remain outside this pair analysis.
