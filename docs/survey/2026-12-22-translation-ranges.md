# Modular intervals and shared range scratch

I compared Release builds based on bb678c23e. For 5,000 comparisons with
different offsets on one sum of 81 words and the same fact version, the
number of scratch resets fell from 5,000 to one. Two local pairs in
opposite orders took 190 and 200 ms before and 40 ms each after. The
probe kept facts fixed and used a no-op update callback to isolate the
shared traversal. These are synthetic times.

The narrow memo already tracks path and global versions and the generation
of shared scratch. A miss can use existing descendants if the generation
still matches and neither walk exhausted its budget. The next root receives
fresh node and choice allowances.

Undoing a translation of an unsigned interval gives a circular interval.
Only use the orders in which it does not wrap. I checked all 256 offsets
and 256 unsigned upper bounds in both polarities at eight bits. Every one
of 98,808 inferred operand bounds contained all its feasible values. Two
strided sets cannot meet if their residues disagree modulo the gcd of
their strides. A zero stride denotes a singleton.

An early return bypassed memo and array-range tests in signed_ranges.
Running that section on the baseline exposed a stale expectation for
multiplying either 7 or 8 by INT_MIN. Both overflow and the comparison
already proves it. The test now requires that result and still checks SAT.

Follow-up issues: none
