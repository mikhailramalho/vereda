# Disjointness encoding in arbitrary-header layouts

PR #2313 sped up ordinary free-order queries but regressed the 32-bit induction RUN of `chain_order_heap`. Serial runs on the same eight CPUs reproduce approximately 3.4 s on main versus 9.6 s with the unrestricted rewrite, with identical FAILED results. The extra cost is in the arbitrary-header step, not walking.

## Query comparison

Ordinary `--dump-smt-too --dump-dir` runs expose the failing base query before induction: dumping forces exact publication and disables the normal partial-base progression. They do not produce the problematic step queries. A temporary diagnostic driver preserved normal base progression while enabling the existing step dump block. Both endpoint-control and unrestricted aligned binaries used that same diagnostic driver. The driver changes were removed before all performance and acceptance measurements. Dumping pushes and pops a query and changes solver preprocessing, so captured-query timings are not the ordinary-run timings.

The k=1 step dumps have the same 698 assertions. Endpoint control is 138,193 bytes; unrestricted alignment is 125,146 bytes. The latter adds 497 equalities (535 versus 38 total) and replaces unsigned order comparisons (450 versus 1,413). Both have 82 additions, two subtractions, 34 extracts and 977 ites. At k=2 both have 826 assertions, 117 additions, two subtractions and 68 extracts. The hypothesized extra modular add/extract circuit is absent in this regression.

The changed pairs are 496 global/global pairs among the 32 aligned four-byte globals and the conditional heap/heap pair. Their forbidden alignment-distance intervals contain only zero, so each replacement is a base inequality. Those global rows also feed the 32-row sorted run. In this arbitrary-header query, replacing endpoint relations with inequalities removes order atoms useful to propagation through that run and its gap checks. A smaller SMT expression is not necessarily an easier SAT problem. The controlled interventions isolate the harmful query representation; operator counts alone do not prove a particular SAT-level propagation sequence.

Two narrower pair-only policies were rejected. Keeping nonzero distance only at the original width improved exStbFb but left heap induction at 9.536 s versus main 3.502 s. Reverting only conditionally active pairs reduced heap induction to 4.772 s versus main 3.416 s, but still regressed; exStbFb also regressed to 4.384 s versus main 4.153 s. Thus neither quotient elimination alone nor the one heap pair explains the whole step regression.

## Retained representation policy and soundness

Arbitrary-header step states select endpoint disjointness before any object placement. Ordinary BMC retains the aligned singleton inequality and uses non-singleton distance only at the original pointer width, without extraction. All other pairs use endpoint comparisons. This decision depends only on the query construction and pair algebra, not time, solver results, benchmark names, bounds, or machine load.

The representation policy lives in `FreeOrderState`, so immediate emission, deferred release, layout snapshots and rollback share it. The setter requires that exact order has not been initialized. Fresh inductive-step states select it in the driver; retained/resumed states retain it. Chain-order constraints, existence/reuse guards, sorted runs and gap checks are unchanged.

For inclusive intervals, `endA < startB || endB < startA` is the original disjointness relation. On nonwrapping aligned ranges the distance identity proved in the earlier survey is equivalent to it. A singleton forbidden quotient interval is equivalently unequal aligned origins. Without a shift, the same identity uses full-width subtraction and addition. Selecting either equivalent relation changes neither allowed layouts nor the meaning of any property. No assumptions about likely addresses or lifetimes are introduced.

The allocation boundary matrix now crosses both representation policies with immediate/deferred emission and conditional/unconditional existence, at 32 and 64 bits. This tests both singleton and non-singleton intervals, mixed observation, empty objects, interval boundaries and absent objects. No C tests were added.

## Measurements

Main is the clean 167af2b30 build with its models. Both heap RUNs and exStbFb have three measurements per binary; other RUNs have one.

| Sample | Main wall / peak | #2313 wall / peak | Fixed wall / peak |
|---|---|---|---|
| heap, -m32 | 0.968 s / 174 MB | 0.721 s / 133 MB | 0.718 s / 133 MB |
| heap, -m32 --k-induction | 3.460 s / 304 MB | 9.574 s / 201 MB | 3.165 s / 290 MB |
| results, -m32 | 7.323 s | 1.410 s | 1.399 s |
| results, bounded nonincremental RUN | 7.359 s | 1.400 s | 1.395 s |
| exStbFb | 4.169 s / 356 MB | 3.386 s / 344 MB | 3.057 s / 334 MB |
| guarded array | 4.697 s | 4.248 s | 4.328 s |

Heap induction k=1 solve medians are 2.201, 7.143 and 2.179 s; k=2 medians are 0.044, 1.555 and 0.043 s. ExStbFb solve medians are 3.292, 2.514 and 2.183 s. Its total SMT bytes over all bounds are 2,102,340, 2,248,159 and 2,232,292, with 1,917 assertions for all three binaries.

All 18 RUN configurations across the nine chain_order sources have matching verdicts and property descriptions; heap repetition and the other samples total 26 measured execution groups. The only positive main-to-fixed wall delta is six milliseconds on a roughly 0.19 s one-past induction case. The sample has no material regression; shared-machine measurements cannot establish a universal performance guarantee.md contains every RUN and raw artifacts retain each execution.

## Acceptance

The expanded address unit suite passes all seven tests. All four full `vereda` CTest parts pass, each with 2,293 tests and zero failures, in 123.08, 133.55, 188.29 and 137.25 s, below the 295 s limit. Guard mutation catches all 22 mutations in 303.959 s with zero unnoticed or invalid; no anchors changed. All measured verdicts, property descriptions and property-file result kinds match main. The normal driver has no diagnostic capture changes. A final synchronized rebuild and both expanded separation matrices also pass (11.04 s together).

Follow-up issues: none
