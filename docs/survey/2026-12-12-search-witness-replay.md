# Replaying first-match searches in violation witnesses (#1260)

The checkout predates the search summary. The local #1140 draft
(d95bd6ade) finds the first match but records a scalar summary for a
nonempty skipped prefix. The witness writer refuses to cross that marker.
At bound one the failing regression reported FAILED and no witness on
both architectures. The safe twin was already provable in the draft.

## Why the header can be replayed

The imported #1140 matcher accepts a read-only search with a single
unit-stride index and a constant target. The walker considers representable
indices within the concrete object. A leaf tests eligibility and equality.
Each internal node chooses the left child's first hit if it has one,
otherwise the right child's. Induction over this tree gives the first
eligible hit. Unless existence folds to true the loop still unwinds,
including its bounds checks.

Let s be the first index read (after a possible preincrement) and r the
first matching index. Exactly the reads s through r execute. For offset
k the loop continues when k < r - s and exits when k = r - s. The trace
therefore has r - s + 1 header visits. Even the largest count fits the
unsigned index width because s and r are nonnegative signed indices.
The branch successor determines the source outcome, including when LLVM
inverts the comparison.

The range uses the entry guard. Substituting s + k for the free check
index preserves every possible index because modular addition by a fixed
s is a bijection for each input. The closed interval guard still limits
checks to executed reads. The exit bindings use r independently of k.
When both source outcomes cannot be mapped, the existing scalar marker
still protects the skipped prefix.

The writer normally drops a final branch immediately before the target.
A replayed exit completes the sequence even when the body never executes,
so it stays in the witness. The regression forces four continuing visits
and an exit at the first loop, then just an exit at the second loop.
It checks the sequence and its length in ILP32 and LP64.

Follow-up issues: Support search branches whose source outcomes are missing from the IR metadata.
