# Observable object address permutations (#2216, #2228)

2026-12-19-observed-objects.md narrows this to objects whose address the
program observes, decided per object, and lets those meet at one past.

Metadata-only retention could put a dead function before a string at 0x1000
(#2216); cleanup ignores `llvm.compiler.used` metadata. The early slot fixes pairs
but excludes reverse orders of three or more objects (#2228).

## Encoding

`observesAddressOrder` covers integer conversions, ordered comparisons, constant
addresses, assembly and memory punning; `exposed` conservatively tracks escape.
Equality alone needs no order freedom. A counted relation check that prunes
failures also needs none: different-object failure depends on provenance, and
surviving comparisons stay within one object. Filtered, disabled and multi-property
checks retain freedom. Address-agnostic modules keep the original bump chain.

Exposed bases vary independently; hidden objects retain their chain, whose frontier
exposed placements never advance. Finite base-table reads place only their possible
objects; opaque reads retain complete coverage, including future allocations.

A buffer holds up to W exposed ranges, where W is pointer width, plus hidden ranges.
Relevant pairs require `past_i < base_j || past_j < base_i`, guarded by both
placements existing and neither reusing an address. Hidden/hidden pairs use the
chain. When full, commit the buffer to immutable sorted runs and start another.
This capacity bounds local work, never object count or permitted permutations.

A binary counter merges equal-size runs using bitonic networks on actual bases.
Active rows sort before inactive rows; adjacent active intervals are separated.
A pending interval uses binary search to fit between neighbors in every committed
run. Several pending intervals may share a gap and interleave with committed ones.
Ground fresh-owner equations at numeric lookups strengthen unique ownership.

Fresh construction costs O(NW + N log² N), with no hidden-only scans. Alignment,
nonoverflow, `FirstPage`, low heaps and reuse/lifetime checks remain. Rollback restores runs, buffers, exposure indices, owners and flags.

## Soundness

Buffer pairs and the hidden chain separate pending intervals. A sorted run
represents exactly its active inputs; a gap check separates a new pending interval
from every interval in that run. Committing disjoint pending intervals preserves
this invariant across merges. Conversely, fix any valid physical layout: sorting
determines each run, and every pending interval has its actual gap. Thus every
observable order is admitted while hidden objects stay in their unobservable
canonical chain. Ownership follows from disjointness; reused placements retain
the existing lifetime-dependent checks.

## Verdicts

At both widths, TRUE denotes SUCCESSFUL and FALSE denotes FAILED.

| Test | Main | Early slot | All pairs | Exposed pairs | Buffered runs |
| --- | --- | --- | --- | --- | --- |
| Three-object reverse order | wrong TRUE | wrong TRUE | FALSE | FALSE | FALSE |
| Four-object permutation | wrong TRUE | wrong TRUE | FALSE | FALSE | FALSE |
| Impossible cyclic twin | TRUE | TRUE | TRUE | TRUE | TRUE |
| 0x1000 after-object assertions .1–.4 | wrong TRUE | FALSE | FALSE | FALSE | FALSE |
| 0x1000 union failure | wrong TRUE | FALSE | FALSE | FALSE | FALSE |
| Crossing low heap safety | TRUE | TRUE | TRUE | TRUE | TRUE |
| Hidden successor failure | FALSE | FALSE | FALSE | FALSE | FALSE |

Multi-property, filtered and stale-annotation cases retain FALSE, including later
assertion failure. Buffer cases cover interleaving, absence, shared gaps, interior
overlaps and rollback at both widths: up to 0.40 seconds, with 60-second timeouts.

## Cost

Median wall seconds / peak MB; main `ce445bb60`, early slot `6fb17b542`.

| Test | Main | Early slot | All pairs | Exposed pairs | Buffered runs |
| --- | ---: | ---: | ---: | ---: | ---: |
| esbmc/32_floppy | 35.87 / 1,021 | 32.77 / 1,241 | 85.47 / 1,458 | 42.79 / 998 | 37.34 / 1,003 |
| esbmc/github_223 | 64.78 / 531 | 71.65 / 540 | 70.29 / 537 | 63.49 / 533 | 54.85 / 528 |
| esbmc-unix2/26_exStbKey | 21.28 / 749 | 24.19 / 743 | 23.90 / 741 | 21.43 / 732 | 19.88 / 737 |
| vereda/lib_sin_false | 4.43 / 322 | 4.58 / 322 | 4.43 / 323 | 4.28 / 322 | 4.08 / 325 |

All four retain FAILED; `github_223` stays FUTURE and `26_exStbKey` KNOWNBUG.
At bound 1 csmith04 had 67 placed objects, 57 exposed and ten hidden: 2,166 pairs.
Checked relations now leave its chain enabled. It retains FAILED at bound 16:
main 1.93 / 104 versus buffered 1.93 / 105, instead of growth beyond 3.3 GB.
The initial solve returns to 0.05 seconds / 68 MB. Rust's heap assertion has 80 placed
objects, 37 exposed and 43 hidden; its local-pair bound is 2,257.

The exposed-pair 32_floppy case had 35 objects and 550 pairs. Its residual cost was
traced to `rangeBound` in `src/walker/walker.cpp`: `checkSatAssuming(guard, n > bound)`
returned SAT after 10.16 seconds, establishing no usable bound. That optional proof
remains; the buffered walk takes 9.65 seconds, with 4.1% total wall
cost above main and 1.8% less memory. Constraint construction is not dominant.

Follow-up issues: #2240
