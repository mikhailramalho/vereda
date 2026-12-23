# Batch instruction checks and index summary replay

A Release build compared to 76baac707 on x86-64 Linux used three input
modules with 5,000 pairs of nondeterministic calls and operations in one
basic block. With --dump-ir-only --ub-div-by-zero-check --ub-count-zero-check
--ub-pointer-check, the median IR preparation time in three paired runs for
unsigned division was 1,044 ms before and 78 ms after. Count-zero took
63 and 77 ms and loads took 86 and 82 ms. These shorter measurements
varied under concurrent load. All three prepared modules matched byte
for byte after stripping the progress messages.

Separate dominance queries from insertions so the inserted checks do not
invalidate instruction order before the next query. In the walker, simplify
the counted predicates and the nonnull test under the current path facts.
A lazy map of reachable call positions shares the suffix scan across
summarized calls up to the next reachable violation. The sparse witness
test checks repeated sites and replay inside a summary. No isolated
speedup is claimed for witness generation or guard simplification.

Follow-up issues: none.
