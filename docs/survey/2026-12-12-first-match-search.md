# Exact first-match summaries for read-only array searches (#1140)

In loop-acceleration/array_4.i, the first loop writes 1,023 arbitrary
integers and the program stores zero at index 1,023. ScalarEvolution
cannot count the next loop from the induction variable alone. On main
the store loop was summarised, but at bound 2 the search still had a
reachable back edge. At bound 1,025 main proved unreach-call.

## Finite first-match encoding

The matcher accepts an integer load compared for equality on exit with
a constant. Its address advances one element per iteration. The sole
header phi either supplies the index directly or advances by one before
the load and feeds that value back. The body can only advance the index
and branch. Volatile and atomic loads, other effects, additional paths
and threaded programs stay with the ordinary walker.

The walker uses the entry facts to bound the initial index s. It takes
the intersection of the remaining whole elements in the concrete object,
the nonnegative signed index range and the indices whose scaled GEP
offset fits the signed pointer width. The final read must be in this
intersection. This also ensures every increment up to it is representable.

## First zero in a summarised fill

The first version expanded the whole object on each attempt. A short
counterexample could cost hundreds of thousands of reads before the
first solver query. The size of an implicit array no longer determines
the amount of expansion.

For a direct nondeterministic fill preceding a search, let r be its
usual array of fresh inputs. Introduce a fresh index z of the same width
as the iteration counter k. Give the nondeterministic call the value

    if k == z then 0
    else if k < z && r[k] == 0 then 1
    else r[k]

Every concrete sequence is still possible. Set r to that sequence and z
to its first zero or the trip count if it has none. The count fits
the counter's width. Conversely every choice gives nonzero values before
z and zero at z if reached. Encoding the call itself keeps the store,
other uses of the input, and witness replay consistent.

The walker records the data array after a contiguous, unconditional
fill from offset zero. Reuse requires the same base, data term, guard
and element width. A symbolic overwrite that changes the array invalidates
this evidence. Constant stores overlay the backing in the known-byte map.
Stop at the first affected element or the fill's end, whichever comes
first. Require an in-range ordinary load there that folds to the target.
For a zero search from zero the answer is min(z, stop), compared before
narrowing to the search width. For a constant fill the answer is the
start if the fill value matches, otherwise stop. Neither case instantiates
the array one element at a time.

## Explicit bytes

Otherwise use only a contiguous prefix already materialised in memory.
For each candidate j from the lower bound of s, form a pair

    (s <= j && A[j] == target, j)

using ordinary memory reads. Combine adjacent intervals in a balanced
tree, with L before R

    (L.hit || R.hit, ite(L.hit, L.index, R.index))

By induction the first component means that some eligible index matches.
When true, the second is the least such index. A definitely successful
left subtree needs no right subtree. The walker accepts only a definitely
true root hit. For example a stored sentinel at or beyond the greatest
possible start suffices. If the proof fails, ordinary unwinding retains
the missing-sentinel path, including any invalid read. No assumption is
added that a match exists.

This expands the finite prefix condition into array reads and Boolean
terms. Its space is linear in the explicit prefix in the worst case.
It works with the existing lazy memory lambdas, whose definitions are
instantiated on reads. Binding an index in a solver quantifier alone
would leave those instantiations outside its scope.

## Checks and exit

A fresh index k covers s through the selected index inclusive. Replaying
the header under this guard preserves the scaled-index extent check and
the load's usual bounds and lifetime checks. Any violating read can
choose its own k. A later position cannot witness a failure. The exit
has the original path guard and memory, with header values recomputed
at the selected index and the loaded value equal to the target. The
free check index does not choose the exit. The trace marks skipped
iterations as an abstract scalar summary.

## Verification

At bound 1 the two explicit-array regressions on main both gave UNKNOWN in ILP32
and LP64. The summary proves the safe assertion and refutes its negation
at the same bound. The start is symbolic, a zero precedes it, a symbolic
element may stop the search and two more zeros follow. The 32-bit run
reports successful checks for both the scaled offset and the load bounds.
A separate IR regression still fails at the first invalid read when the
array has no sentinel.

On array_4.i the new walker summarises both loops and proves unreach-call
at the first bound. The longer run and the termination check retain the
successful verdicts from main.

The two 20,000-element regressions also change from UNKNOWN at bound 1
to the expected verdicts at both widths. The safe case reads the selected
element and independently chooses an earlier position to check. The
false case can stop at index 3. The signed-index policy test now runs
with summaries disabled alongside the successful summarised case.

Follow-up issues: Support symbolic object sizes and searches whose sentinel requires a solver proof. Extend the fill encoding to nonzero targets and symbolic overwrites.
