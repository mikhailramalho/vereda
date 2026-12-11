# A narrow weighted ranking control for issue 1446

The old `tests/vereda/termination_weighted_wrap_false.c` did not reach the
weighted code. C promotes `x` before `3u*x`, so the multiply consumes a zero
extension rather than the header phi. `propose()` requires the phi itself.
The file remains a modular-update nontermination control; its comment now
states that limitation and points to the unit test.

The new case in `tests/weighted_ranking.cpp` constructs LLVM IR directly at
width 8. The exit contains `mul i8 %x, 17`, followed by addition of the other
header phi `%y`. Both phis must be below 60. The two possible updates are
`(x - 1, y + 1)` and `(x + 1, y - 33)`, retaining i8 modular arithmetic.
For a transition that continues the loop, the bounds exclude update wrap,
and the integer rank `17*x + y` decreases by 16 on either branch. Neither
individual phi nor the unweighted sum or difference decreases strictly on
both branches. Thus acceptance needs the discovered weighted candidate.

A rank descent of one was insufficient to distinguish the mutation: the
modular exit guard excluded the relevant boundary crossings. Descent by 16
allows `(30, 10) -> (29, 11)`: the integer rank goes from 520 to 504, and the
i8 exit operands are 8 and 248, both greater than 5. With only two extra bits,
the signed i10 rank goes from -504 to 504, defeating descent. With the current
`extra = bits + 2`, coefficient 17 has five active bits and the reconstructed
rank uses 15 bits, comfortably representing the rank and its signed headroom.

Temporarily replacing only the weighted `extra = bits + 2` with `extra = 2`
and rebuilding made `vereda/weighted_ranking` abort at case 24 (width 8,
coefficient 17): `ranking()` returned false instead of the expected true.
All preceding cases passed. The old C regression still passed with this
mutation. The production source was then restored byte for byte.

This is a lost-proof regression, not a demonstration of an unsound TRUE.
Strict descent of even a modular finite rank is a sound termination argument;
headroom preserves the intended integer weighted expression and avoids losing
this proof. The original claim that this byte-wrap control established
soundness of headroom was too strong.

No C test body was added or changed. As an additional check, the retained C
control compiled with clang and `-fsanitize=address,undefined`; a two-second
native run was killed by timeout with no sanitizer diagnostics, consistent
with nontermination (a timeout alone is not a proof). Its verifier result is
UNKNOWN at bound four. The restored focused tests both pass. The requested
suite shards each report zero failures out of 2053 tests: 98.78 seconds with two skipped, then 107.58 seconds
with three skipped. Full build and test results are recorded in `/tmp/1446-REPORT.md`; the requested report directory is read-only
in this sandbox.

Follow-up issues: none; no new mechanism or unresolved implementation work.
