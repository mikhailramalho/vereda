# Following analysis dependencies beyond structural cutoffs

A limit on the number of proposals controls the cost of validating
them. A limit on operand depth also discards a single useful proposal
when its operands happen to share a long expression.

## Register projections

Walk the operands in postorder, stopping at header registers. Use the
same total integer operations as the recurrent program audit, including
its restrictions on shift counts. A comparison is also admissible when
its operands pass this walk. Pair sibling PHIs by predecessor and memoize
the pair of values reached. The work depends on the number of distinct
pairs, which can be quadratic, even when the number of routes through
the graph is exponential. Matches produce proposals only. Initiation
and preservation still have to hold for the complete program. The
existing budgets on proposal attempts and generated claims stay in place.

The native test places the only useful update on the fifth input edge,
reverses its sibling's predecessor order and doubles the same register
24 times. The detached expression contains 26 operations including
the truncation and comparison.

## Ranking and cell updates

A deterministic helper can occupy multiple basic blocks. The existing
acyclic call and control flow audits run before the return cache is
enabled. All exits must return and all callees must also be deterministic.
The cache key still includes the incoming path condition.

Follow rotating steps until a register repeats, recording the direction
of each modular increment. A rotation must return to the first step and
all steps must agree in direction. The rank query still checks the full
transition, including wraparound.

For cell orbits, represent each known load or update as the value of the
cell on entry plus a modular offset. Resolve helper arguments at the
call site. Visit reachable helper blocks in reverse postorder and reject
back edges, disagreeing incoming cell offsets or conflicting return
offsets. A value PHI is usable only if all its inputs have the same
offset. This covers LLVM sinking stores into a common successor.

## Address and index analyses

A field layout follows each GEP once, checking the stride of every
variable contribution. Address roots and address reconstruction share
the check for constant offsets and page-local tag bits. A dynamic mask
or an ambiguous second pointer makes the root unknown. The stack-local
proof memoizes both success and failure per formal and actual binding
and checks every intermediate displacement. The range calculation
consults each operand at its own use.

For guard conditions, memoize both polarities separately for a fixed
index. An active cyclic dependency contributes the full range. Negation
reverses the polarity. Taking a complement of a coarse true range could
exclude feasible values from the false case. In particular, a zero
bitwise AND on wide integers does not require either operand to be zero.

## Validation

I compared release builds at 47bbd4a0c and this change with LLVM 23 on
Linux x86-64. At bound one with the termination property, each of the
following results held for both -m32 and -m64. Times are verifier
seconds from single runs under concurrent load.

| Probe | Baseline | This change |
| --- | --- | --- |
| Nine rotating i8 steps | UNKNOWN 28.07–28.27 | TRUE 0.219–0.221 |
| Same rotation in C with 32-bit integers | UNKNOWN 0.083 | TRUE 9.27–9.31 |
| Cell helper with a common increment | UNKNOWN 0.015 | TRUE 0.010 |
| Cell helper with a stuttering branch | FALSE_TERMINATION 0.014 | FALSE_TERMINATION 0.014 |

The 32-bit proof costs more than declining the proposal at once. The
regression fixture uses unpromoted byte arithmetic to exercise the same
rotation with a cheaper query.

I varied the increment over 1, 3, 5 and 7 and set the other branch to
the same increment, one more, zero or its negation. Across both widths
there were eight proofs with equal increments, eight counterexamples
with a zero increment and 16 UNKNOWN results. No conflicting offsets
produced a proof.

On the first invocation of 85 existing ranking, address, layout and
induction fixtures, all verdicts matched. Summed wall time was 23.21 s
on the baseline and 23.05 s here, with maximum peak memory of 81 and
82 MB respectively.

The final CTest selection covered termination, ranking, induction,
address and layout fixtures and native analysis checks. It passed
3,677 tests and skipped 58 FUTURE and two KNOWNBUG cases, with no
failures or skipped CORE tests.

Follow-up issues: none.
