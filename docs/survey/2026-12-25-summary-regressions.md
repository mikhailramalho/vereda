# Resuming a summary and preserving concrete loop state

Review of #2760 exposed two cases where representing more state
symbolically cost precision or time and one where witness generation
lost the concrete prefix. These measurements use LLVM 23 in Release mode
on the same host. Times are from the verifier.

## Resumed scalar visits

The helper in rs3c.c takes three trips. By the time the bound lets
the helper finish, the enclosing counter has already advanced. Requiring
the summary to start at zero prevented certification of its witness.

Check the recurrence at the saved absolute index against every incoming
state. Both the representative visit and every earlier blocker must lie
in the remaining interval. Keep the concrete prefix in the witness. The
symbolic body and the final partial visit cannot label a branch on the
first iteration after that prefix.

The LP64 wrapper found the violation with n equal to 1000 at bound 7 in
38 ms and produced a 2,063-byte witness. Main 66212dc00 took 138 ms
at bound 1001 with a 294,184-byte witness. The compact sequence matched
the prefix and target of the original sequence. Replaying the input
natively with undefined-behavior checks reached the target. Both ILP32
and LP64 proved the adjacent safe control where the threshold is 1004.

## Concrete row updates

A short deterministic inner writer can use the ordinary concrete
unrolling allowance. Each symbolic row index used to charge growth
again, preventing completion of the enclosing loop. The existing short
loop and unrolling policies still decide eligibility. Fresh inputs,
resumed writes and symbolic induction states retain their ordinary paths.

The nested 1000-by-4 example changed from UNKNOWN to SUCCESSFUL in
40–48 ms at both widths, plain and with k-induction. The default
induction run completes at bound one. Explicitly limiting the search
to one step disables this unrolling allowance and still gives UNKNOWN.
Across 36 variations of counts, exits and checks the writer change
recovered six proofs and six violations without losing prior verdicts.

## Full-domain projection

For a single affine register an odd constant step permutes all values
of its width. Binding that register to a new modular coordinate gives
the solver an equivalent and sometimes harder formula. Retain its
arbitrary value instead. An even stride can exclude values. Two
individually full ranges can be correlated. Both cases keep the
shared coordinate, as checked on an even stride and a pair of odd
strides at both widths.

| kinduction_expression_product | ILP32 | LP64 |
| --- | ---: | ---: |
| main | 0.666 s | 0.690 s |
| Initial #2760 | 29.882 s | 30.192 s |
| Revised projection | 0.680 s | 0.670 s |

The combined Release build passed 2,775 of 2,798 selected CTest runs.
The remaining 23 were all marked FUTURE. Both widths retained the
OpenBSD, multidimensional and standard_compareModified_ground proofs.

Follow-up issues: none.
