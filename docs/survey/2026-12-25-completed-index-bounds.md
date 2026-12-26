# Count outer visits using a completed child update

The loop guard may test a value updated in a child. For example, a
three-visit child increments the counter three times and its parent
subtracts two. The outer step is one, but LLVM ScalarEvolution sees the
child's exit PHI. The guard fallback introduced in #2761 asked LLVM
directly while the exit evaluator used the completed recurrences from
#2760. Use the latter for the normalized integer guard operand too.

The existing proof still requires a unit step in this loop, an invariant
limit and, for inclusive tests, exclusion of the maximal endpoint. The
walker must still establish the child trip count. The tests keep a
non-unit step, a potentially endless child and an inclusive unsigned
maximum outside the new proof.

On main ab797da6b the safe and unsafe examples both reached UNKNOWN
at incremental bound four. With this change the safe example proved
at bound one (15 ms), and the unsafe example reached the actual error
at bound one (12 ms). These are single local LLVM 23 runs at 64 bits
using unreach-call. Both outcomes also held with k-induction at 32 and
64 bits. The safe example combines signed and unsigned strict and
inclusive comparisons and includes zero visits.

In separate runs with unwind four, all four comparisons proved for
each of a direct index, reversed operands and an offset index. All four
unsafe variants reached the error beyond the unwind bound. An extra
increment per visit exposed the expected overshoot in every variant.
A child with a potentially unreachable stopping value kept the unwind
failure in all four.

Follow-up issues: none.
