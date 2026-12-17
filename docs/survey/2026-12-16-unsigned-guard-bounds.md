# Unsigned bounds for guarded updates and nonzero starts

The comparison for #1944 found nine safe loops that k-induction proved
for signed inputs but left UNKNOWN for unsigned inputs even with #1942.
Restricting the unsigned limit to INT_MAX recovered all nine. A modular
difference at the original width loses the order for larger distances.

## Candidate selection

The extra candidate pass inspects unsigned comparisons with a header
phi and a loop-invariant limit. For a strict upper guard inside the
loop, a count updated by zero or one suggests an inclusive bound at the
header. The search follows incoming values through merge phis and selects.
Known bits identify increments such as `i & 1`. This is a proposal only.
The guard may protect just one of several updates.

For an increasing unit index starting at a nonzero or symbolic value,
propose `i <= n`. When the index and a bit count have ordered constant
starts, also propose `i - s >= i0 - s0` and `s <= n`. The original gap
can prove a strict bound. If the loop is skipped at n = 0 with i0 = 1
and s0 = 0, the entry check rejects `i <= n` while the other two bounds
can still establish the property. Each subtraction zero-extends both
operands first, so the signed range of the difference covers the entire
unsigned input domain. The program arithmetic and induction checks stay
unchanged.

## Validation

The local sample used 29 distinct C loop shapes, each with a signed
nonnegative or unsigned nondeterministic limit, and
`--k-induction --max-k-step 16`. The baseline at `aac0c7886` and the
branch base `60dc6291a` differ only in CI, documentation and test tooling.
The combined experiment linked the recurrence producer from `541f0c690`
into a separate binary built with this change.

| Build | Signed proved | Unsigned proved |
| --- | ---: | ---: |
| Main | 24 | 9 |
| This change | 24 | 18 |
| This change with #1942 | 24 | 24 |

All nine recovered unsigned cases proved at k = 1. The five shapes
remaining UNKNOWN for both types use a disequality guard, a countdown,
a bottom-tested loop, a variable inner start or a scaled increment.

The checked-in regressions cover equal starts, a skipped loop, a strict
gap, nested and sequential loops, and guarded updates at 32 and 64 bits.
Three negative controls check invalid entry ordering, a faster increment
and an unguarded alternative arm.

Follow-up issues: #1945.
