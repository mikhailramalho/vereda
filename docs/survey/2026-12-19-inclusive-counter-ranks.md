# Inclusive inner counters with guarded bounds

The loop behind bubblesort-alloca-2 has an inner counter j starting at 1
and continuing while j <= i. Its outer counter i starts at n - 1 and
decreases while nonnegative. The caller replaces out-of-range n by 1.
The comparison of array elements affects only the memory writes.

For a w-bit counter with a constant odd stride, rank by the number of
additions modulo 2^w until the counter equals the type maximum. This
distance is well-defined because the stride is coprime to 2^w. Signed
comparisons use the signed maximum. Every backedge decreases that
distance provided the maximum cannot take the continuing edge. The bound
can vary. Each inner loop and called function still needs its own proof.

To exclude the maximum as a possible bound, check dominating comparisons
and translate excluded values back through constant adds and subtracts.
Check each incoming edge of a phi separately. For a helper with only one
use, a direct call from the entry function, also check its actual argument.
In the sort, the only input to subtraction by one that would produce
INT_MAX is INT_MIN. The caller rules that out on entry and the outer
guard rules it out on each subsequent iteration. Unresolved searches
stop after 64 value visits and leave the existing proof paths available.

## Measurements

Compared Release builds with LLVM 23.1.6 against a391fe3cf. Used
SV-Benchmarks eb5dbd4c217, the YAML input and data model,
`--property termination --max-k-step 1`, and a six-second wall cap per
run. The 374 tasks came from termination-crafted, termination-crafted-lit,
termination-nla, termination-memory-alloca, termination-15,
array-memsafety and termination-dietlibc.

Both bubblesort-alloca variants and c.08-alloca improved from UNKNOWN
to the expected TRUE. The 172 other proofs, 17 FALSE_TERMINATION results,
179 UNKNOWN results and three timeouts stayed unchanged. The CTest
selection `rank|terminat` passed 1,239 cases and skipped 198. This
includes three promoted guard tests, nested unit and odd strides, and
controls for an unguarded maximum and a stride that can skip the maximum.

This proof does not settle 4NestedWith3Variables-1 or the cohencu1/2
guards. In the latter two, choosing INT_MAX as the unconstrained limit
makes every signed comparison succeed under modular arithmetic.

Follow-up issues: #2247
