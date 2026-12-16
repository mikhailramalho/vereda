# Sparse octagon merges on hardware circuits

Issue #1936 reproduces on main at `621ec3fc4`. With k-induction and
`unreach-call.prp`, the LP64 SV-Benchmarks task
`hardware-verification-bv/btor2c-lazyMod.exit.5.prop1-func-interl.c`
finishes affine analysis in 0.392 s and reaches the 60 s timeout before
reporting an octagon result.

## Cost and change

The octagon state already stores only explicit relations between scalars.
The old merge still enumerated every same-width pair of common keys for
both signs to discover which rows to combine. A diagnostic run on exit.5
showed over 5,000 nontrivial merges in 15 passes. Many had over 300 live
keys and only two to four differing unary facts.

The new merge indexes the common keys in result order and collects the
ones with differing facts while combining scalars. It visits each stored
row whose endpoints survive, skipping rows already processed from the
other input. It then considers implicit rows only among differing keys.
This enumerates the same two cases as the previous predicate. Ordering
each difference by result position preserves its sign across renaming and
opposite input orientations. The transfer functions, widening, narrowing
and induction checks are unchanged.

For n common keys, e stored input rows and d differing scalars, expected
enumeration cost is O(n + e + d²) with O(n) temporary space. Dense cases
still process all required rows. There is no time or size cutoff.

## Validation

An isolated Release run with the same 60 s timeout and 8 GiB address
space limit finished affine analysis in 0.396 s and octagon analysis in
5.490 s. The verifier proved TRUE at k = 29, including witness replay,
in 42.363 s wall time with exit status 0 and 637 MB peak memory.
Concurrent runs of exit.3 and anderson.7 returned the expected TRUE and
FALSE_REACH in 38.076 s and 4.011 s respectively.

The native invariant candidate test keeps 512 select results live and
checks a nonzero difference across reversed phi order. With that test
included, the unit executable took 5.896 s with the original octagon
implementation and 0.588 s with sparse merges. The Vereda CTest label
had 6,763 passes, 261 skips and zero failures.

Follow-up issues: none
