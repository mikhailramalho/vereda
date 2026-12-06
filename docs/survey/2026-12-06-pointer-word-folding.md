# Stored pointers in nested choices (#987, not adopted)

On list tasks (`list-properties/simple_built_from_end`, `memsafety-broom/dll-middle-data`)
solve time grows far faster than the formula, and loads of stored heap pointers go through
`fromAddress` and a base subtraction. An intact direct store and load already rejoins its
bytes and cancels the base. A nested nullable choice such as `ite(g, ite(h, p, q), null)`
with nonzero offsets is different: extraction keeps the object and offset as two projections
of the same word, the "made from an integer" test (object zero, offset nonzero) stays
symbolic, and the stored provenance gains an `IntProvenance` arm, so the load also builds
address recovery.

Three changes were tried and dropped. Distributing whole-word loads over pointer choices
left DLL formulas unchanged and made the list formulas and solve times worse; extending the
constant-choice fold through projected object choices, and a broader distribution, grew the
formulas further.

An exact fold was then built. `Terms::land` recognised zero tests on the complementary high
and low slices of one word and proved, over the choice DAG, that every leaf has a nonzero
object or a zero offset; `Terms::eq` folded projected comparisons whose leaves all give the
same constant. Both are equalities for every assignment, and any leaf that could be made
from an integer kept the original predicate. The nested store and load then returned the
identical pointer term, and recovery still resolved an integer pointer against a later
allocation. On the workloads it changed nothing that mattered: every List, DLL and LEDs
dump was byte-identical, Topro's k=23 query shrank by 0.05%, and Topro's peak memory after
the walk rose from 820 to 1,062 MB from the memoised proofs. The two list programs store
pointers to the start of their allocations, where the existing offset test already folds,
so their growth lies elsewhere. The fold was not adopted.

The seven `pointer_word_*` tests stay. Each runs at -m32 and -m64: a list traversal and an
integer pointer stored in a nested choice and recovered against a later allocation are
SUCCESSFUL; a partial overwrite of a stored pointer, a conditional store followed by a joined
load, an aliasing store, a memcpy of a pointer and a load after free are FAILED. Their verdicts
match on main and with the fold.
