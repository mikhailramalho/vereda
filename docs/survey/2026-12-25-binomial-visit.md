# Checking the successor in a shared binomial basis

The scalar witness proof compares one real transition with the
recurrence evaluated at the next visit. The original comparison for
s10132.c spent over 18 seconds in the solver with witness generation.
The same verification without a witness took 31 ms.

Use Pascal’s identity to write each successor coefficient in terms of
the current visit's binomial coefficients. The probe requires the
current visit to be strictly below the trip count, so the next visit
index cannot wrap. The registers still use their own modular widths.
All other recurrence evaluations retain the original formula.

With LLVM 23, unreach-call and max-k-step 4, the combined release
build proved the original in 47 ms on ILP32 and 44 ms on LP64 with
witness output. Without witness output both took 32 ms. The reduced
CORE fixture reproduced the slow query on the previous revision.
The unsafe twin has one violating input pair, 4 and 0, and checks
both witness values and the target.

Follow-up issues: none.
