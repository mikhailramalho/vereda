# Proving consumer properties on an arbitrary prefix element

The induction step already checks exact written prefixes and bounds suggested
by masks. A consumer often needs less than the producer's exact values. For
example, a loop may choose between several nonnegative values on each visit
and the subsequent check needs only nonnegativity.

Use the same comparison extraction as post-loop proposals for unreach-call.
A comparison between a loaded element and a constant gives a bit-vector
range, including wrapped ranges. A comparison with its index can propose
element equality to the index. Pass suggestions back through direct copies.
The choice of object, comparison, polarity and copy chain only determines
which proposal gets tested. None of these facts is assumed.

The existing prefix checker verifies the actual entry and every back edge
for an independent symbolic index. It keeps the exact expression when
available for a single writer. Multiple stores can propose a common
consumer property even when no one store describes the result. Every store
still runs in the transition.

For a range, the arbitrary array maps each prefix element outside the range
to its lower endpoint. This preserves every array satisfying the hypothesis.
The domain guard is local to each index, so an empty prefix imposes nothing.
A predecessor load sees the same array at its own index. When the producer
reads its output, the proposal can include the initial seed before the
first iteration. The entry check must then establish the seed. The equality
case checks the entry snapshot outside the prefix as well.

Counter capacity, address storage, data-only replacement, rejection under
uninitialized-byte checking and the ordinary base obligations are unchanged.
This is a proof-only extension for the existing single-counter prefix domain.
The exact array summaries still supply concrete values when applicable.

## Measurements

Compared Release builds against d17259f44. Seventeen small sources at each
of -m32 and -m64 used incremental k-induction and unreach-call up to bound 8.
All 20 safe runs changed from UNKNOWN to a proof at bound 1. They include
conditional stores, a copy, two consumers, a consumer loop, signed and
unsigned comparisons, a disequality and two predecessor relations. All
14 unsafe runs still reached the error, including skipped stores, a wrong
predecessor update, a bad seed, an overlapping byte write and a check inside
the producer.

With arrays shortened to seven elements all 34 outcomes agreed with explicit
unrolling without summaries at unwind 20. Moving the failures to index 15 in
five cases per architecture gave ten UNKNOWNs at bound 8 and ten real
counterexamples at unwind 20.

An early prototype stored the element predicate in the range field for
scalar candidates. A base-visit prefilter then tested it on an empty sum
(zero), incorrectly discarding a useful proposal on array-lopstr16/break-2.
Element goals now have a separate field. A new positive-value regression
excludes zero. Both main and the corrected version proved break-2 at k=1
on both architectures.

For all 440 unreach-call rows in Arrays.set I used the declared architecture,
incremental k-induction with step 2, 4 GiB per process and a five-second
measurement limit. I compared a fresh main build to the final binary by task.
Both produced 200 expected successes and 103 expected failures, with the
same 137 timeouts. Four rows sensitive in preliminary runs were repeated
in alternating order with 30 seconds. Both builds solved all four twice.
The gain here is on the controlled proof examples. No broader corpus gain
has been established. Final focused CTest covered 586 checks, with 576
passes and ten existing skips.

Follow-up issues: none
