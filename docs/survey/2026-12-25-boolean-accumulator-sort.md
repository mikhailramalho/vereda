# Boolean accumulators in arithmetic summaries

A loop carries a flag in an LLVM i1 phi and branches on that flag to
decide whether to update it. On main 7458eb7c2 the first inductive step
of this loop aborted in mkNot. The guarded sum matcher accepted the
flag, then foldStep supplied a one-bit bit-vector as its arbitrary
starting value. Reconstructing the edge that skips the update requires
the Boolean negation of this value.

Both bounded reductions and arithmetic folds use bit-vector accumulators.
Move the bounded reduction's existing i1 exclusion to the point where
the two summaries select their accumulator. A Boolean accumulator then
keeps its normal transition and the ordinary induction and base checks.
An integer sum with a Boolean guard remains eligible.

I tested a loop that records whether its counter has reached three,
with an unsigned trip count from zero to seven. With both ILP32 and
LP64 layouts, the original binary aborted at bound one on both checks.
The patched binary proved the flag implies at least four iterations by
complete unwinding at bound eight. It refuted the stronger assertion
that the flag implies at least five iterations. The focused CTest run
passed all 60 checks, including the existing guarded sum and ghost
accumulator tests.

Follow-up issues: none.
