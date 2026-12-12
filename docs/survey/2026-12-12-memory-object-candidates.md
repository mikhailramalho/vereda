# Checked memory object candidates for #35 (#1100)

## Decision

Extend the existing written-prefix producer first, when adding support for
pointer walks. Keep the allocation-site interface as a design until there
is both a producer and an induction state that covers the objects a read
can observe. A field value at a read does not by itself justify an
invariant at an earlier loop header.

The [generator survey](2026-12-07-invariant-generators.md) predates
[checked written prefixes](2026-12-12-written-prefixes.md). On this
checkout, `analysis::Candidate::prefixStore` already carries a store from
the retry in `reachableCandidates`. The walker checks a proposal against
the actual memory and the snapshot for that particular entry. This gives
us an in-tree source and a checker for a subset of the one-object case.
There is still no imported site summary in that interface.

## What the examples actually require

I inspected the prepared ILP32 IR of the three heap examples.

* In `heap_ptr_walk`, the writer stores 7 directly through the pointer phi
  `%p.0`. The reader has a different phi `%q.0` with the same malloc root.
  The producer in `src/analysis/candidates.cpp` requires an integer phi and
  an indexed GEP at the store. Even a successful writer proof needs a
  checked transfer of the final range into the reader and a proof of the
  reader's position before using the value.
* In `array-fpi/s1if.c`, the store of 1 uses an integer index. The retry
  logs a written prefix at `%for.cond`. The second loop needs the complete
  range, bounds on its own index and the relation `sum[0] == i`. Just
  proposing the prefix leaves the step inconclusive.
* In `list-properties/simple-2.i`, the two calls are at 532:19 and
  538:16. The first header phi selects the first call or the latest
  successful second call. **The current tail has no initialized h at that
  header.** Line 537 writes the old tail before allocating the next one.
  The final write after the loop covers the last tail, including the
  zero-iteration case. Eva reported 1 *or uninitialized* for the site.
  Assuming 1 at allocation could prove a program missing the final write.
  The second loop starts at the first site and loads a link to advance.

## What a proposal names

Give the claim a header, stable candidate id, activation guard, selector
and range. Use a distinct payload from scalar affine terms and include its
contents in structural comparisons. Reuse the id only for an unchanged
claim. Resolve names in the prepared module before attempting a step.

| Component | Interpretation |
| --- | --- |
| Site | The allocating LLVM call in its function. All dynamic executions of that instruction belong to it, including calls through a wrapper. |
| One object | Site plus a header-available pointer root selecting one generation. Resolve it in each arrival's state. |
| All objects | Site plus a predicate on its live generations, for example identity different from the current tail. |
| Range | Object-relative byte offsets `[lo, hi)`, element width in bytes and an integer bit pattern per element. Start with contiguous complete elements. |

An external location needs module, function, file, line, column and inline
context to resolve a unique instruction. Reject ambiguous or absent matches.
An address or a solver object number saved from another walk cannot identify
a generation. Record the site on successful allocation, carry it through
joins and checkpoints and distinguish fresh generations even under address
reuse. A null result creates no member. Initially decline realloc and
unmodelled lifetime changes.

Use the target layout for field offsets and byte order. For the example
node, h occupies `[0,4)` at both widths. For a pointer walk use
`[0, offset(p))` relative to the malloc root at zero. With the guard true,
check root identity, liveness, extent, ordered aligned endpoints and
representability before narrowing any arithmetic. For example calculate
`4*i` at a widened width and check it against the object size. One-past is
an admissible endpoint. Empty ranges impose no data condition. A nullable
root can guard a proposal, but proving a use still needs the guard.
Keep normal access, initialization and provenance checks independent.

## One object without solver quantifiers

Let D be the current data array. For a range-only claim define

```
paint(D, x) = if lo <= x < hi then byte(value, x - lo) else D[x]
bad = arrival && active && (!valid || D[w] != paint(D, w))
```

Here byte selects the appropriate lane modulo the element width. Use a
fresh unconstrained offset w for the comparison. A satisfying assignment
exhibits a bad bound or a differing byte. UNSAT establishes extensional
equality. Implement the lambda with `Memory::summarise` and compare selects
as in `Memory::prefixData`, using the storage index when the partition
stores whole elements. Retain the concrete, separate, compatible partition
requirements of `prefixObject` for the first version.

Check every real entry before installing a hypothesis. At an arbitrary
header use the guarded lambda over ordinary havoc, preserving all other
partitions. Every satisfying array is a fixed point, so the hypothesis
covers them all. Using the entry snapshot outside the range would assert
a stronger frame property. The existing equality prefix checks that
property explicitly. Execute the real body including aliases, then check
bad on every back edge with successor endpoints and fresh witnesses.
Never use one arbitrary select equality as the entire hypothesis.

For the pointer producer, propose a constant simple store through a phi
seeded by a dominating malloc and advanced by one element. Check common
object, offset alignment and `0 <= offset(p) <= 4*n <= size` with the
range. At entry the offset is zero. On a continuing edge the position
differs from the end, so the store covers exactly the next element.
On normal exit prove equality to the end before transferring the full
range. Check the corresponding bounds for q from zero and preservation
through the reader. Check all early exits separately. A skipped store
can leave a hole and must refute the proposal.

## A site needs a proof over generations

For the build header of simple-2 use both sites. Track a live tail p
belonging to their union. Every live member except p has an initialized
h equal to 1 and a link to a live base in the union. On successful
extension the old p acquires both facts and the fresh generation becomes
the exception. Check the failure path separately. After the two final
stores every member has h equal to 1 and a link that is null or another
live member. Prove that the traversal starts in the union and each load
preserves membership or ends the loop. This suffices for reach-error
safety even without a proof that traversal terminates.

1. At entry check the guarded predicate for every existing member of a
   finite exact heap. For an abstract predecessor require an equivalent
   checked transfer covering all generations. Never infer coverage from
   the allocations seen in a bounded run.
2. For preservation choose an arbitrary old generation g and a fresh byte
   witness. Retain shared identity, live state, size, data and provenance
   so a load or write through any alias sees the same object. Instantiate
   the precondition for g and each observed old generation at the header.
   Partial instantiation only weakens the hypothesis. Check the successor
   for g and separately for every fresh successful allocation. The old
   arbitrary member plus all new members exhaust the possible violations
   only if the heap transition represents every concrete history.
3. At allocation start with ordinary malloc bytes. At each store consider
   guarded overlap, including partial byte writes, copies and indirect
   writes by callees. For an unchanged member with unchanged eligibility
   carry the proved fact forward. For a changed one check the new fact
   before assuming it again, or leave it unavailable until rechecked at
   the cut. Recheck a change of eligibility even without a store, such as
   advancing p. Free removes the live member, leaving dangling aliases
   subject to ordinary checks. Drop the proposal on an uncovered effect.

The current `auditHeap` and `heapHeader` cannot supply that transition.
They bound historical representatives by pointer roots per size, admit
one outer loop and exclude loads through historical heap links. Two sites
can have the same size. One root can expose unboundedly many nodes. Adding
a site tag alone fixes neither coverage nor traversal. A shared historical
heap or a separately proved list abstraction is a prerequisite, as in
[the heap design](2026-12-12-private-heap-induction.md).

For either selector, accept only discharged obligations. On SAT, unknown,
a missing check or an unsupported transition remove the claim and replay
dependent proofs without it. Keep ordinary base and property checks.
A counterexample to the candidate alone cannot report a program failure.

## Source and validation

Use the IR store producer for the pointer case. For sites the first
external experiment would be an Eva API exporter of loop-head bases,
field offsets, values and initialization alternatives. Its read annotations
and Goblint's scalar witnesses in the earlier survey cannot provide that
contract. Treat any proposed strengthening, including the tail exception
and link closure, as a separate checked obligation. No new external tool
was evaluated here.

The two `kinduction_site_field` regressions allocate up to three nodes at
one instruction. At the build header only the head can still lack h.
Both tests initialize it before traversal. With three nodes, a store through
the head's link writes the middle node's h at a nonzero offset. Writing 1
preserves the claim. Changing just that write to 2 must reach the error.
The tests exercise bounded execution and protect against a future unsound
assumption. They do not demonstrate induction over an unbounded list.

I compared main `d7e67cdc8` and checkout `79346ef2b` using LLVM 23,
`--k-induction --max-k-step 8` and the unreach-call property.
The five benchmark inputs came from sv-benchmarks `eb5dbd4c217`.
I reconstructed the pointer walk from the generator survey, with
reach_error on a failed assertion and free after the read loop.

| Input | Width | Main | Checkout |
| --- | --- | --- | --- |
| const, eq1, conflict_branch4 | 32 | SUCCESSFUL | SUCCESSFUL |
| simple-2, s1if | 32 | UNKNOWN | UNKNOWN |
| heap_ptr_walk | 32, 64 | UNKNOWN | UNKNOWN |
| kinduction_site_field | 32, 64 | SUCCESSFUL | SUCCESSFUL |
| kinduction_site_field_false | 32, 64 | FAILED | FAILED |

The checkout reports that the heap audit needs one entry loop for
simple-2. Removing that gate alone would still leave the historical-link
problem. The bounded safe twin completes at bound 4. No answer changed.

Follow-up issues: Extend checked prefixes to pointer walks and reader transfer, prototype an Eva site exporter, and prove historical heap coverage and link closure before enabling site candidates.
