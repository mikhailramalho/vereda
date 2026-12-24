# Numeric fields across heap generations

A history row summarizes multiple objects. Looking up a particular
generation in that row could equate distinct objects or forward the
last write to every allocation. This experiment takes the field
invariant idea from 2LS (TACAS 2020) and proves a common set of possible
integer values by induction over allocations. It is independent of the
pre-loop address proposals in #2579.

## Certificate

Start with an integer load at a fixed displacement from a header PHI.
Use the existing extent analysis to walk the complete PHI and select
graph, requiring all non-null origins to be malloc or calloc calls
inside the loop with the same fixed extent. The initial values from
outside the loop can only be null. Null retains the ordinary read.

On each backedge a pointer can retain an arbitrary earlier generation
or introduce a fresh one. Check that an initializing store dominates
every PHI edge or select use through which each allocation can enter
the recurrence. A failed allocation may bypass the store and carry
the old pointer. Checking dominance of the entire latch missed this
case in the first prototype.

Audit writes across the whole loop. Only in-bounds stores directly into
fresh objects after a successful allocation qualify. Overlaps must
write the same typed field and contribute every alternative, including
conditional overwrites. The alternatives are integer constants, function
arguments and selects over them. Any possible update through an older
alias, partial overwrite, release, unknown effect or nested iteration
invalidates this certificate. The ordinary independent history read then
remains available. The certificate restricts the original observation
on non-null paths. Historical reads remain independent and exact reads
preserve correlations with other values. Pointer identity, link contents,
checks and memory updates retain their existing semantics. The proof
needs no acyclicity assumption.

## Measurements

I compared d6990cfa4 and this change with unreach-call, k-induction
and a measurement maximum of five on 16 small inputs at both pointer
widths. Five variants went from UNKNOWN to a proof at bound one on
both widths. These used a saved pointer that could skip arbitrarily
many generations, varying the delay, allocation failure path and
choice of initial or overwritten tag. On the checked-in two-tag case
the single paired runs took 0.600 to 0.147 s at 32 bits and 0.764 to
0.113 s at 64 bits. Both versions proved the two-site control and left
an identity-only comparison UNKNOWN.

All 18 negative runs still reached FAILED. They exercised a whole-field
alias, a byte alias, a skipped initializer, conditional overwrites, a
pre-existing object, another allocation site and replacement after free.

For comparison with #2579 I used the first ten sorted unreach-call
YAML inputs in each of heap-data, list-simple, heap-manipulation and
forester-heap with their declared data model. At maximum k of four,
12 seconds and 3 GiB, both builds returned 11 TRUE and nine FALSE.
Four UNKNOWN and 16 runs without a verdict on main became five UNKNOWN
and 15 without a verdict. Repeating the one difference, shared_mem1,
with a 40-second limit gave UNKNOWN on both in 10.826 and 10.623 s.
There was no verdict gain on this sample. The limits only govern
measurements.

## Correlation with the newest record

The first implementation at 3825a4f47 replaced even an exact load
with a fresh choice of allowed values. If the program stored the same
choice in a scalar and the new record, it lost that equality. With
unreach-call, k-induction and maximum k of three, both 32- and 64-bit
runs returned UNKNOWN, where d6990cfa4 and 3b0e86c01 proved the property.
The same loss occurred for an XOR comparison and a repeated load.

Keep the original load and conjoin the proven membership condition
to the path guard, allowing any result for a null base. All three
comparisons now prove on both widths. The newest-record fixture proves
at bound one. When the two choices are independent, every comparison
still yields a counterexample. The 32 outcomes on the original small
inputs above were unchanged. Twelve adverse variants at both widths,
including skipped initializers and writes through aliases, remained
UNKNOWN at one and produced counterexamples at five, matching direct
unrolling at five. The 40 SV-COMP inputs retained the same 11 TRUE and
nine FALSE results, with six UNKNOWN and 14 without a verdict.

Follow-up issues: none
