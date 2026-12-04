# Round the exact timestamp difference in difftime

On both supported x86 data models, subtracting two signed timestamps in an
integer one bit wider than time_t is exact. The old model converted both
timestamps to x87 extended precision before subtracting. Both expressions
produce the same integer difference, with magnitude at most 2^64 - 1.

The new model converts that difference to double once. It enables floating
environment access for the conversion and returns negative zero on exact
cancellation under downward rounding. Main failed the downward signed-zero
test on ILP32 and the directed rounding endpoint test on LP64. Both builds
of the new model pass the endpoint, halfway and signed-zero tests for all
four rounding modes. A native comparison against extended-precision
subtraction and glibc found zero bit differences for 400,000 pairs on each
data model, including repeated equal timestamps.

In a paired run against ebbd4b6d with camada 0.27, the imported
time_h_difftime_antisymmetry test took 18.15 s on main and 2.00 s with
the change. Solving fell from 18.10 to 1.95 s and peak memory from 87 to
51 MB. All five existing difftime fixtures kept their expected verdicts.

In the 200 s paired run, all 17 ReachSafety tasks kept their correct
verdicts. Combined CPU was 676.93 s on main and 677.74 s with the change.
The eighteenth fixture, uthash_SFH_test9-2.i with unlimited k steps,
reported SUCCESSFUL on both builds and took 101.77 and 103.14 s of CPU.
None of these fixtures called difftime in the prepared IR.
