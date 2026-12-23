# Sharing constant-leaf choice traversal

A comparison and a constant projection both need constant leaves. The
comparison can rebuild a Boolean DAG, while a projection used by a mask
or slice must collapse to a single word. Both now use Terms::foldLeaves,
with the leaf operation supplied by the caller.

Projection still stops at a branch with two nonconstant arms or after
512 choices. Comparison still rejects a choice at depth 32 or a 128th
distinct (choice, depth) pair. It validates the entire shape before
building terms, then memoizes the Boolean DAG by term. Slice prediction
retains its own (term, slice) worklist for nonconstant operands.

On 0481cbdfc and the change, tests exercise the last accepted choice and
first refusal for each limit, and compare symbolic fallback against
Bitwuzla. Six paired SMT dumps at unwind 3 matched byte for byte for
array_choice_nested_globals, array_choice_read_false, choice_bytes_load_false,
choice_bytes_cycle_safe, array_choice_word_loop and esbmc-cstd/isspace.
The focused Vereda CTest selection passed 2,014 and skipped 68.

A local Release probe repeatedly extracted the low byte of a chain of
512 choices with a common low byte and compared a 30-choice prefix to
rotating unsigned thresholds. For 40,000 pairs on one CPU the median of
eleven alternating trials went from 672 to 642 ms. This checks that the
shared implementation keeps the long chain inexpensive. It does not
measure end-to-end verification.

Follow-up issues: none
