# Which bits of a counter can a witness use?

In kinduction_witness_resume_safe.c only the low bit of each counter
affects the assertion. LLVM's bit-tracking dead code elimination
(BDCE) replaced the input of the final mask with zero. The optimized
recurrence therefore takes values 4 and 0, but the C counter can also
be 6. The witness incorrectly claimed an upper bound of 4 and
divisibility by 4. The proof of the safety property remains valid.

For reachability witnesses with induction, collect demanded low bits
before BDCE, taking the minimum across plain SSA assignments to each
local declaration. A signed guard needs every bit. In a wrapping
affine sum, a factor of two discards one high bit, so 2*i - j still
works when only the low 31 bits of a 32-bit i survive. A singleton
congruence modulo a power of two can be weakened to the shared low
bits. The four counters now get parity predicates. Analysis and
induction continue to use the original IR facts.

The native check compiles the exported predicates at both widths.
It accepts all 625 combinations of five even values and rejects an
odd first counter. Main c53ae6ea6 fails this check. All 79 previous
induction runs with witness output on stdout kept their verdicts
and predicate text. All 118 focused tests passed.

Fixes #1730.
