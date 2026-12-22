# Reuse control-flow analysis across pointer slot queries

A scan can encounter many loads through merged global addresses. Each query
used to compute the same dominator tree, loop information, reducibility and
eligible PHI blocks whenever it reached a PHI. Keep those facts for the
duration of one scan of unchanged IR. Each query still walks its own actual
arguments and offsets and enforces the original limits. A new scan starts
empty.

In a direct LLVM 23 probe with 1,500 successive diamonds in one function,
each merge selected one of two global pointer slots and loaded through it.
Three paired runs on the same Release library took a median 2.239 seconds
with a fresh cache per load and 2.14 milliseconds sharing the cache. Both
returned two slots per query. This measures lookup alone, excluding IR
construction and solving. The direct slot tests share facts across queries
at both widths, including calls with different actuals and rejected PHIs.

Overflow settling also had duplicate work within a single function. Keep
the discovery order of proved intrinsics while indexing membership, and
pass the initial operand ranges to the dominator walk. This avoids querying
the same uses again before any mutation. A synthetic module with 6,000
unresolved signed additions and observable overflow bits produced identical
IR to 98d570955. Median process wall time over eight alternating pairs was
226 versus 225 milliseconds. This control exercises the range fallback and
does not measure a speedup from indexing successful proofs.

Follow-up issues: none.
