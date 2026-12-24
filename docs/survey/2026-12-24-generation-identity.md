# Distinguish carried allocations and links to older generations

One history row can describe several different objects. The scalar
induction step already uses independent Boolean observations for
historical pointer equality. Keep those observations unless a proof
at the comparison itself rules out equality. This extends #2582 without
changing pointer tags, loads, stores or reachability checks.

## Proof

Require a sequential, non-nested loop with no releases or unaccounted
effects. The extent audit checks all origins, following PHIs and
selects. Outside inputs must be null. Every non-null alternative is
a positive-size allocation in the loop. A successful allocation is
therefore distinct from every prior live generation.

For two header pointers, start with the obligation that equality
requires two nulls. The worklist pairs PHI inputs from the same incoming
edge and considers all alternatives for other choices. A null operand
discharges an obligation. Seeing the same non-null source on both
sides rejects the proof. A new allocation is distinct from another
new allocation and from any header value other than a possible shared
null. The remaining obligations are pairs of carried pointers. Checking
this closed set simultaneously permits rotations, swaps and retention.
The entry case follows from the null inputs. Compare normally when both
pointers are null.

For a chain of pointer loads compared with its root, check each distinct
field displacement with the complete write inventory from #2582. Every
link must have been initialized before its owner can enter the header.
All overlapping stores must agree on the field and write null or a
pointer carried into that iteration from the same closed set of sites.
Each non-null link therefore leads to a strictly older allocation.
The entire path precludes equality when every dereferenced base was
non-null. Test those bases on this actual path. The proof makes no
assumption about acyclicity elsewhere. A partial store, update through
a possible older alias or release prevents the corresponding proof.

## Independent check

I enumerated the reachable equality partitions of three initially null
registers. Each step chooses one of two simultaneous assignments.
Digits 0 to 2 select the old register, 3 means null, and 4 selects the
same fresh allocation throughout the step. Check for a non-null first
register equal to the second. Rename non-null objects by first occurrence
in the tuple after each transition and stop on revisiting a partition.
These are the 24 pairs of assignments used for the C and oracle runs.

| Safe | Unsafe |
| --- | --- |
| `401 / 040` | `004 / 404` |
| `420 / 401` | `404 / 224` |
| `431 / 014` | `421 / 224` |
| `421 / 421` | `411 / 004` |
| `040 / 404` | `420 / 114` |
| `244 / 104` | `204 / 114` |
| `142 / 242` | `400 / 004` |
| `400 / 041` | `414 / 004` |
| `404 / 424` | `244 / 004` |
| `241 / 141` | `114 / 240` |
| `422 / 400` | `004 / 414` |
| `144 / 414` | `422 / 124` |

At maximum k of five with unreach-call and k-induction, 3fb9c6995
proved five of the twelve safe cases and the new build proved all
twelve, at both pointer widths. All twelve unsafe cases still gave
counterexamples on both builds and widths. The first collisions were
after two to four transitions.

## Linked records and broader tests

The original saved-pointer identity control from the field experiment
now proves at one on both widths. The 32- and 64-bit runs took 0.119
and 0.100 s, against 0.370 and 0.340 s for UNKNOWN on main. On the
saved pointer compared with its previous link the new runs took 0.136
and 0.116 s against 7.435 and 16.555 s for UNKNOWN. These were single
runs under load using the same -O1 build settings.

Across 46 small inputs on both widths, with maximum k of four or five
and 20 s per run, all 56 negative runs retained FAILED. This includes
self-links, release and replacement, writes through aliases, two nulls,
a common outside input, and the independent-tag twin from #2582. The
eleven existing proofs survived, including the newest-record test.
Seventeen UNKNOWN and two timeouts became proofs. Three cases remained
UNKNOWN or timed out on each width when the source independently
reloaded the preceding link at each guard. Two observations of a history
row still have no shared identity.

With each intermediate pointer held in an SSA value and guarded, links
of two, three, four and six hops changed from UNKNOWN to a proof at
one at both widths. The self-link twins still gave UNKNOWN at one.
Direct unrolling to five found all eight counterexamples.
Under induction with maximum k of five and 30 s, both builds found
five counterexamples and timed out on the four-hop 64-bit twin and
both six-hop twins.

The first ten sorted unreach-call YAML inputs from each of heap-data,
list-simple, heap-manipulation and forester-heap used the declared
width, maximum k of four, 12 s and 3 GiB. Both builds gave 11 TRUE
and nine FALSE. Four UNKNOWN and 16 runs without a verdict became
seven UNKNOWN and 13 without a verdict. No verdict gain was measured
in this sample. All time and bound limits were for measurement only.

The focused induction selection covering heap, history, pointer,
points-to and frame ran 309 tests with four skips and no failures.

Follow-up issues: none
