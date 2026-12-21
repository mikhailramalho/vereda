# Exact free address order cost

## Port after #2304

#2229 made the free address order exact, which doubled 27_exStbFb's solve time and memory (2.8 s / 202 MB before, 4.2 s / 357 MB on main at 167af2b30). The extra 1,460 assertions are pairwise separation constraints between placed objects. This change writes each such pair as one aligned distance comparison. `DeferredRange` now carries origin, constant size, alignment and observation status as well as inclusive endpoints and the activity guard, and `reserveRange` emits the comparison for each eligible pair, both immediately and when `emitFreeOrder` releases deferred ranges. Sorted runs, lifetime reuse checks and chain-order constraints keep their formulas.

The allocation boundary matrix in tests/memory_addresses.cpp runs with immediate publication and with deferred publication followed by `Terms::releaseChainOrder`, at both pointer widths.

## Pair-count experiments after the port

The new target is approximately 2.8 s and 200 MB on exStbFb. None of the tested pair-count reductions reaches it or improves on the distance-only port, so none is retained. These are measured negative results, not closure of that target.

Instrumentation of allocation, placement, and lifetime events finds 83 allocated objects and 37 placed ranges at the last bound: 17 observed and 20 hidden. The hidden objects are 14 static objects and six stack objects, all with unconditional existence. None of these hidden lifetimes ends before a relevant observed allocation. The lifetime transitions ending objects in this sample concern observed objects. There are no heap ranges among these 37 placements. Thus certainty-based lifetime or region elision removes zero of the 340 observed–hidden relationships here. Complementary and structurally exclusive active guards already fold through `Terms::land`; their implications emit no layout assertion. No solver satisfiability query or assumption about likely lifetime overlap was introduced.

A current `State::dead` fact is a point-in-time fact. It cannot by itself justify removing a historical layout constraint: placement is lazy, states join, and stack lifetimes can restart. Heap vacancy (`heapLive`) also describes a state, not every time when a particular allocation existed. No new lifetime-elision rule is retained without a proof covering those cases. Likewise, stack, static and code placements share the high address region here; treating their kinds as disjoint address regions would be unsound.

The baseline has 476 explicit pairs at the last bound: 136 observed–observed and 340 observed–hidden. Four exact union representations were implemented and measured separately. All preserved the exStbFb verdict and passed the allocation boundary matrices; all regressed substantially.

| Encoding | Explicit pairs at last bound | Hidden union queries | Median wall (s) | Median solve (s) | Median peak (MB) | SMT bytes over all bounds | Asserts over all bounds |
|---|---:|---:|---:|---:|---:|---:|---:|
| Main 167af2b30 | 476 | 0 | 4.207 | 3.322 | 357 | 2,102,340 | 1,917 |
| Retained aligned distance | 476 | 0 | 3.399 | 2.532 | 344 | 2,248,159 | 1,917 |
| Symbolically sorted hidden runs | 136 | 34 | 118.567 | 117.637 | 615 | 2,292,384 | 1,099 |
| Known high-chain order, binary search | 136 | 17 | 18.608 | 17.699 | 430 | 2,127,243 | 1,018 |
| Known order, existential gap index | 136 | 17 | 11.060 | 10.173 | 414 | 2,091,495 | 1,050 |
| Known order, Boolean interval tree | 136 | 17 | 25.014 | 24.101 | 603 | 2,143,645 | 986 |

The final restored-port remeasurement gives main versus port medians of 4.153 versus 3.385 s wall time, 3.272 versus 2.512 s solve time, and 357 versus 344 MB peak memory, with the same SMT and assertion totals.

Each timing is the median of three no-semantic-flag runs, with SMT dumping enabled. Wall time includes the front end. Counts of explicit pairs distinguish member-wise assertions from aggregate union queries: the Boolean tree still contains linear-many interval predicates inside each union query. Smaller assertion counts do not imply a smaller or easier solver circuit.

Soundness of sorted runs: sorting live hidden intervals and requiring the observed interval to occupy a gap is equivalent to separation from every member. Inactive entries must be removed or skipped. Keeping each member's endpoint allows all internal gaps; replacing the entire run by its convex envelope would exclude layouts and was not used. Deferred publication may process hidden ranges first because conjunction order does not change the permitted layouts; later insertions still require checks against earlier observed ranges.

Soundness of known-order runs: non-heap hidden placements follow the existing high chain in their actual placement order, which can differ from allocation order. For two active successive ranges, the next allocation base is strictly above the earlier past endpoint. Widening hidden ranges by one byte before the base can make their padding endpoints touch, but their starts and ends remain monotone. A predecessor end and successor start therefore suffice to characterize separation from the entire run. Heap placements were excluded from this shortcut because they can occupy the low page. Conditional rows were compacted in the known order, with a live count bounding every query. The existential variant constrained its gap index to that count and checked both neighbors; it added no preferred gap. The Boolean variant used the middle live interval to discard the opposite subtree only after proving separation on that side, and checked both subtrees when the middle interval was absent. These identities preserve every original interval constraint and add no block-packing restriction.

The retained regression extends the 32- and 64-bit separation matrix with twenty hidden objects, live and absent conditional rows, legal internal gaps, observed allocation before or after the hidden objects, and lazy placement reversed relative to allocation order. It rejects overlap with every live member. No new C files were added. Experimental machinery and tracing were removed from the final implementation; patches and measurements remain with the local experiment artifacts. The expanded matrix passes on both the baseline and retained-port libraries. Final validation has matching signatures and property descriptions for 376 named RUN configurations and 333 unique probe configurations; thirteen paired probe timeouts remain inconclusive. All four final CTest parts pass, each with 2,293 tests and zero failures, in 120.36, 118.97, 186.53 and 136.58 s. Guard mutation catches all 22 mutations with zero unnoticed or invalid. No mutation anchors changed.

## Measurements before the port

## Baseline and attribution

Temporary allocation and placement instrumentation found:

| Bound | Allocated objects | Observed objects | Placed objects | Placed observed / hidden | Separation pairs |
|---|---:|---:|---:|---:|---:|
| 1 | 82 | 16 | 36 | 16 / 20 | 440 |
| 2 | 82 | 16 | 36 | 16 / 20 | 440 |
| 4 | 83 | 17 | 37 | 17 / 20 | 476 |

The null pseudo-object is excluded. Observation is the encoder's conservative address-observation classification. Placement is lazy, so counting declared SMT base symbols would not give the allocated-object count. The first 440 pairs are C(36,2)−C(20,2). The last object adds 36 pairs. There are 476 distinct constrained pairs at the final bound and 1,356 pair assertions summed over the three dumps.

| Bound | Historical asserts | Main asserts | Main minus historical | Historical SMT bytes | Main SMT bytes |
|---|---:|---:|---:|---:|---:|
| 1 | 115 | 555 | 440 | 28,588 | 66,513 |
| 2 | 145 | 637 | 492 | 27,038 | 73,375 |
| 4 | 161 | 689 | 528 | 1,909,378 | 1,956,034 |
| Total | 421 | 1,881 | 1,460 | 1,965,004 | 2,095,922 |

Before #2304, `Memory::place`, through its `reserve`/`separate` lambdas, emitted the separation assertions. Each dump contains the original 440 two-comparison disjointness shapes: an OR of unsigned comparisons at bound 1, and the equivalent negated AND of negated comparisons at bounds 2 and 4. Bound 4 adds 36 guarded disjointness shapes. The remaining net 104 differences are other normalized bound/layout forms, 52 at each of bounds 2 and 4, rather than another 104 object pairs. In a shape multiset comparison, these bounds have 87 versus 35 and 88 versus 36 non-pair bound/layout assertions, respectively; backend splitting and normalization mean dumped assertion counts are not counts of new calls to `addLayout`. Raw dumps and the normalized shape ledger are retained with the experiment artifacts.

The existing encoding already skips hidden–hidden pairs and uses sorted runs above its pending buffer. Simply adding the proposed at-least-one-observed condition would therefore change none of these 440 pairs.

## Implemented cut and soundness

The candidate replaces each eligible pair's two endpoint comparisons by one unsigned circular-distance comparison, after dividing both bases by their common power-of-two alignment. When that forbidden distance interval contains just zero, it uses unequal bases. Symbolic sizes, non-power-of-two alignments, and an interval covering the quotient address space retain the original expression. Pair guards and sorted runs are unchanged.

For a base A, let pA be its prefix padding (zero observed, one hidden), and qA its inclusive suffix (max(size−1,0) observed, size hidden). Overlap with B forbids the circular difference B−A in [−(qB+pA), qA+pB]. Both bases are multiples of g=2^k, their common alignment. Consequently the forbidden quotient differences are [−L,R], where L=floor((qB+pA)/g) and R=floor((qA+pB)/g).

If L+R < 2^(w−k), disjointness is exactly `unsigned((B/g−A/g)+L) > L+R`, with arithmetic in w−k bits. For L=R=0 this is unequal bases. Widened host arithmetic checks the bound before narrowing constants. Existing placement constraints prohibit wrapped ranges. The identity is used under the unchanged existence and non-reuse guards, where the alignment constraints hold.

This is equivalence to the original interval formula, not a restriction to a preferred layout. Every real compiler/runtime layout previously represented remains represented for every observed comparison. Arbitrary observed order, one-past adjacency, zero-sized starts, conditional objects, and the old reuse rules are preserved. New allocation-level boundary matrices check both pointer widths, mixed observation, alignments, unequal sizes, both sides of interval boundaries, and absent conditional objects.

## Measurements

exStbFb, no flags, median of three:

| Binary | Total times (s) | Median total (s) | Median walk (s) | Median solve (s) | Peaks (MB) | Median peak (MB) | SMT bytes | Asserts |
|---|---|---:|---:|---:|---|---:|---:|---:|
| Main | 4.174, 4.226, 4.170 | 4.174 | 0.590 | 3.559 | 357, 357, 356 | 357 | 2,095,922 | 1,881 |
| Candidate | 3.114, 3.115, 3.131 | 3.115 | 0.563 | 2.521 | 345, 345, 345 | 345 | 2,239,931 | 1,881 |

All six runs return FAILED for `main.array-bounds-violated.2`. Total time falls about 25%; peak memory falls only about 3%. SMT text grows because a distance expression is longer text despite cheaper Boolean arithmetic. The pair count and assertion count do not fall. The memory goal remains unmet.

One no-flags run per additional sample:

| Test | Main total / peak | Candidate total / peak | Verdict, both |
|---|---|---|---|
| thread_handle_guarded_array | 4.238 s / 191 MB | 3.932 s / 190 MB | SUCCESSFUL |
| 32_floppy | 130.966 s / 1,416 MB | 127.033 s / 1,413 MB | FAILED |

The floppy runs used a 300 s timeout. Neither additional sample got slower in these measurements.

Rejected experiments: symbolic rank slots introduced substantial solver symmetry; eagerly committed sorted runs also solved poorly; batching separation assertions cost 20.537 s / 500 MB; comparing raw distance against two constant bounds cost 11.963 s / 465 MB. An ownership-array approach was discarded because the current term builder's lambdas implement read semantics, not the extensional semantics that approach needs.

## Validation and integration

The named-test sample contains 358 RUN configurations across 292 source tests. Three further source tests require unsupported ESBMC/CPROVER builtins and are skipped by the standard runner. Main and candidate have identical return codes, verdict signatures, failure property IDs and violation descriptions. This includes 108 unsupported FUTURE configurations and two dump-only configurations with no verdict; there were no timeouts. The 333 probe configurations, including the available run-script flag sets, match on those same signatures. Thirteen unbounded configurations time out on both binaries at 120 s and remain inconclusive. No main FAILED becomes candidate SUCCESSFUL.

All four full `vereda` CTest parts passed: 2,289, 2,289, 2,288 and 2,288 tests, zero failures, with wall times 130.48, 127.34, 185.87 and 123.92 s. Both new C++ boundary tests pass. No new C tests were added.

`ninja check-guard-mutation` passed: 20 mutations in 352.244 s, zero unnoticed or invalid. No mutation anchors were changed. A final comment correction clarifies that the reserved intervals include both endpoints; the verifier was rebuilt after this comment-only edit.

Follow-up issues: none
