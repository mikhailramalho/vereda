# Share comparison folds and term traversal

The four ordered integer comparisons follow the same sequence of folds.
A private template now selects signedness and strictness from the opcode
while retaining the public constructors. The matching extension is a sign
extension for signed comparisons and a zero extension for unsigned ones.
Two equally zero-extended values compared as signed still narrow to an
unsigned comparison because both sign bits are clear.

Scalar copying and substitution now use the same iterative postorder walk
over up to three children. Each operation supplies its own lookup and
completion callbacks. Substitution still records unchanged nodes separately
from rebuilt terms, while copying validates scalar operations and stores
results in the destination's term space.

Floating-point classification shares the lazy signed-class mask handling.
The native path still uses structural equality to distinguish signed zeros,
and the bitvector path can still distinguish signaling and quiet NaNs.

## Checks

The change removes 68 net source lines against 4b0b214ee. With LLVM 23.1.6
and Bitwuzla, all 27 pairs of SMT-LIB files from `--unwind 3 --dump-smt-only`
were byte-identical. The comparison covered 24 runs of existing fixtures
for integer comparisons, path facts, transitive order, scalar loops and
floating-point classification, plus three runs of generated LLVM inputs.

One generated input exercised 1,008 comparisons using the four predicates
with sign and zero extensions from widths 1, 2, 7, 8, 16 and 31 to 32 bits.
The other two runs covered all 1,024 fpclass masks on a symbolic float,
once in native mode and once with `--fp2bv`. Each result was compared
against an independent symbolic integer to keep the predicates observable.

Of 125 focused CTest cases, 124 passed and path_facts_late_branch was
skipped in KNOWNBUG mode. The affected source files also merged cleanly
with the term cache and bitvector fold branches in a scratch copy. The
combined terms.cpp and encoder.cpp passed syntax checks.

Follow-up issues: none
