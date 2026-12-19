# Observable object address permutations (#2216, #2228)

## Encoding

The original bump chain fixed address order to allocation order. Retained
metadata could also place dead functions before a live string, excluding its
address 0x1000 (#2216). The retention cleanup ignores metadata-only
`llvm.compiler.used` initializers and private functions without runtime users.
The early slot allowed one object before the chain, fixing pairs but excluding
reverse orders of three or more objects (#2228).

Replace the slot with disjointness involving exposed objects. The module's
`observesAddressOrder` gate covers pointer/integer conversions, ordered pointer
comparisons, assembly and memory punning. `exposed` conservatively tracks address
escape through memory, calls and returns; analysis-limit fallbacks expose objects.

When `flexibleOrder` holds, exposed objects have independent bases. For each pair
of placed fresh objects with at least one exposed member, require
`past_i < base_j || past_j < base_i`, guarded by both objects existing and neither
placement reusing a freed address. Strict inequalities retain unique one-past
addresses. Hidden objects stay in the bump chain; exposed placements never advance
its frontier. Without `flexibleOrder`, all objects retain the original chain.

Alignment, nonoverflow, the `FirstPage` floor for ordinary objects, nonzero heap
starts, and existing reuse/lifetime checks remain. Pair constraints also separate
exposed ranges from hidden low heaps crossing the first page. Layout rollback
restores chain frontiers and `laidOut` flags; immutable exposure needs no additional
pair registry. The early-slot state and layout-symbol counter are removed.

## Soundness

Every order of the observable fresh objects is admitted, subject to alignment,
bounds and live-range validity. No exposed object has a directed chain edge to
another object: each relevant disjunction accepts either direction. Fix any
observable permutation and choose separated aligned intervals in that order;
hidden objects retain their canonical chain order without adding an
observable-to-observable ordering edge. Hidden intervals can lie between exposed
intervals because exposed placements do not move the hidden frontier.

The conservative exposure contract makes hidden order unobservable; numeric
address recovery considers only exposed objects. Provenance and memory contents
retain their existing semantics. Hidden/hidden pairs omitted from disjointness
are already separated by the chain. For E exposed and H hidden placed objects,
pair constraints decrease from `(E+H)(E+H-1)/2` to `E*H + E(E-1)/2`, plus a linear
hidden chain. Prior-object scans remain, but skipped pairs build no SMT terms.

## Verdicts

At both 32 and 64 bits, TRUE denotes SUCCESSFUL and FALSE denotes FAILED.

| Test | Main | Early slot | All pairs | Exposed pairs |
| --- | --- | --- | --- | --- |
| Three-object reverse order | wrong TRUE | wrong TRUE | FALSE | FALSE |
| Four-object permutation | wrong TRUE | wrong TRUE | FALSE | FALSE |
| Impossible cyclic twin | TRUE | TRUE | TRUE | TRUE |
| 0x1000 after-object assertions .1–.4 | wrong TRUE | FALSE | FALSE | FALSE |
| 0x1000 union failure | wrong TRUE | FALSE | FALSE | FALSE |
| Crossing low heap safety | TRUE | TRUE | TRUE | TRUE |
| Hidden successor failure | FALSE | FALSE | FALSE | FALSE |

The after-object test also retains failure .5 and successes .6/.7. Rollback checks
cover reverse exposed order, hidden-chain order, live separation and absent-object
freedom. Independent boundary-matrix unit cases preserve all assertions and stress
depths with unchanged 60-second timeouts. The targeted regression group has no
failures across 862 entries, including 11 existing skips.

## Cost

Median wall seconds / peak memory MB; main is `ce445bb60`, early slot `6fb17b542`.

| Test | Main | Early slot | All pairs | Exposed pairs |
| --- | ---: | ---: | ---: | ---: |
| esbmc/32_floppy | 35.87 / 1,021 | 32.77 / 1,241 | 85.47 / 1,458 | 42.79 / 998 |
| esbmc/github_223 | 64.78 / 531 | 71.65 / 540 | 70.29 / 537 | 63.49 / 533 |
| esbmc-unix2/26_exStbKey | 21.28 / 749 | 24.19 / 743 | 23.90 / 741 | 21.43 / 732 |
| vereda/lib_sin_false | 4.43 / 322 | 4.58 / 322 | 4.43 / 323 | 4.28 / 322 |

All four cost cases retain FAILED; `github_223` remains a KNOWNBUG fixture.
`32_floppy` places 35 objects: 25 exposed (nine static, nine code, seven stack)
and ten hidden. Its 550 fresh pairs replace 595 all-object pairs; the omitted
45 hidden/hidden pairs are covered by the chain. Pair construction accounts for
about 0.007 s. Memory is 2.3% below main, while wall time remains 19.3% higher.
The residual cost is the `rangeBound` bound proof in `src/walker/walker.cpp`: its
`checkSatAssuming` call tests the path guard together with `n > bound`. Under the
new encoding it returns SAT after 10.16 s of a 10.37 s walk, proving no usable
bound and taking the existing fallback. This solver query dominates the remaining
cost rather than construction of the pair constraints.

Follow-up issues: #2240
