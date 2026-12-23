# Account for native floating literals in folded loops

On 7da19ffa1 the concrete trials on the three poly_1024 threshold tasks
stopped at the header after 1,024 iterations. The entry guard still held,
control was concrete and no claim was open. The growth meter charged
native BVToIEEEFP conversions of constant bits. With two stores of fresh
float results per iteration the allowance ran out before the prefix ended.

The encoder already remembers the bit patterns of native floating
constants. Use that information at scalar observations and back edges,
including the first visit that seeds the growth meter. Require both a
recorded constant and the BVToIEEEFP constructor. The same map can record
a known NaN with a symbolic sign. A conversion from symbolic bits still
costs growth, and symbols, retained storage and explicit bounds keep
their existing limits. A trial that stays concrete can now run longer,
even when its candidate misses the error.

## Measurements

The 46 neural-network FALSE tasks ran with the wrapper, incremental BMC
and k-induction, two CPUs and 60 seconds per task. Concurrent jobs shared
the machine. Main had 36 FALSE and ten timeouts. The change gave 39 FALSE
and seven timeouts with no wrong verdict. The three poly_1024 rows
previously timed out at bound 2047 with 1.30 to 1.36 GiB peak RSS.
They now take 1.03 to 1.90 seconds with less than 72 MiB peak RSS.
The seven activation tasks still timed out at base bound one. Their
solver traces showed abstract floating-point queries completing before
the timeout, with no further bound reached.

A separate GCC build of each source used -m32 -msse2 -mfpmath=sse
-ffp-contract=off and the YAML witness return values in order, trapping
on extra reads. All 39 reached the error, 36 via an assertion and three
via the supplied external reach_error.

The 129 focused CTests passed, including the 1,800-iteration float
accumulator on both architectures and existing explicit bound and
growth controls. Seven alternating runs on ILP32 gave median verifier
times of 58 to 56 ms for float_candidates_safe, 53 to 50 ms for
float_candidates_distinct_safe and 149 to 140 ms for
kinduction_fp_simple_products.

Follow-up issues: none
