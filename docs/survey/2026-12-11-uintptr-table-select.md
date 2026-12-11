# Integer-address tables and reads through known pointer choices

Issue #1541 concerns an integer address selected from a stored table of exposed
object bases. A range search over every exposed object obscures that finite
choice. Converting the stored entries separately exposes their object identities.

## Why the pointer-table twin slowed down

The main binary is commit `d843b02d`; the checkout starts at `67e33ca2`. The
pointer-table `objU` formula is byte-for-byte identical between the unmodified
checkout and the initial table-select fold. A diagnostic in the fold reports
zero applications for `objU` N=128, versus eight for `tabu` N=16.

The fold matches an integer `select` over a store chain containing exposed
base-derived values. The pointer-table load reconstructs pointer provenance
before its integer round-trip, so this twin is already represented by known
pointer/base choices rather than that stored integer-address shape. No type
exclusion, table-size threshold, or work budget separates the two cases.

The intervening object-array partitioning change made a read through a choice
of known pointers flush their bytes and dispatch each byte over separate object
arrays. That preserves values but loses whole-value sharing. Counts of printed
SMT operators for `objU` N=128 show the extra work:

| Operator | Main | Initial fold | Revised |
| --- | ---: | ---: | ---: |
| ite | 1024 | 3552 | 2040 |
| select | 109 | 4096 | 0 |
| store | 512 | 384 | 0 |
| concat | 177 | 1584 | 0 |
| equality | 2176 | 3192 | 2176 |
| base subtraction | 0 | 0 | 0 |
| unsigned range comparison | 0 | 0 | 0 |

Integer and floating reads now first walk the finite pointer-choice DAG. Only
when every leaf is a constant pointer and every byte of its access is present
in the known-byte map does the read join those whole values with the original
pointer guards. An absent byte, unresolved pointer, or field-storage projection
retains the old read path. Pointer-valued loads retain their provenance handling.
The traversal is iterative, shares repeated nodes, and has no size cutoff.

This is exact because known cells already represent the current memory state:
each leaf produces the same little-endian bytes as the ordinary read, and the
same choice conditions join them. Access checks remain in place. Avoiding a
flush does not change memory; later writes still update or invalidate those
known cells through the normal write path.

## Cache and exact table conversion

Each immutable array term owns one cached store-chain description: its entries,
underlying array, constant-index interval and distinctness, base-derived entries,
and entries differing from its default. The cache keeps terms alive and uses
stable storage across nested conversions. Rollback clears base classifications.
It caches no context-dependent converted pointer or coverage verdict. Every read
proves its own index coverage with the existing recorded bounds and entailment
queries, and every entry conversion still validates existence, offset range,
and object sharing.

Ordinary conversion joins stores oldest first, so the newest matching store
wins. The underlying array retains its range conversion unless a contiguous
set of constant stores provably covers the index. Under complete coverage the
unreachable default may reuse an entry. At distinct constant indices, guards
whose stored value equals that default add nothing and are omitted.

For mixed entries at distinct constant indices, only base-derived entries get
individual arms. All other indices retain one range conversion of the original
select. This avoids a separate range conversion and ite for every arbitrary
integer entry. It is exact: at a base arm's index, the original select is that
same stored value; elsewhere the unchanged select is converted. Repeated or
symbolic store indices keep the complete precedence-preserving expansion.
Neither conversion path introduces a size or work cutoff.

## Measurements

Eight reads per generated probe, unwind one, with a 300-second limit per run.
Each cell lists main / revised. Times are seconds and memory is peak MiB.
The control rows are medians of three paired runs. Both control formulas are
byte-for-byte identical between the checkout without the fold and the revision;
the paired measurements show no material change in their cost.
All completed `objU` and `subU` runs are SUCCESSFUL; `tabu` and `sub` are FAILED.

| Probe | N | Walk | Solve | Peak memory |
| --- | ---: | ---: | ---: | ---: |
| objU | 16 | 0.031 / 0.015 | 4.505 / 1.516 | 98 / 74 |
| objU | 64 | 0.095 / 0.113 | 31.186 / 18.355 | 284 / 160 |
| objU | 128 | 0.232 / 0.344 | 96.556 / 70.822 | 833 / 291 |
| tabu | 16 | 0.012 / 0.008 | 8.044 / 0.066 | 173 / 47 |
| tabu | 32 | 0.029 / 0.029 | 32.085 / 0.120 | 296 / 55 |
| tabu | 64 | 0.059 / 0.044 | 66.707 / 0.411 | 503 / 74 |
| tabu | 128 | 0.094 / 0.072 | 296.405 / 1.186 | 950 / 111 |
| sub | 128 | 0.023 / 0.019 | 0.018 / 0.023 | 44 / 44 |
| subU | 128 | 0.020 / 0.017 | 0.238 / 0.227 | 50 / 50 |

The repeated-read cost probe uses SMT-only dumping to isolate walking. It performs 2,000 constant-index stores into one
`uintptr_t` table and 200 reads at distinct symbolic indices. One entry is an
object base; 1,999 are arbitrary integers. Each selected integer is constrained
to null or that base before a non-null dereference, keeping the program valid.
The SMT retains a chain of 1,999 stores over its first-entry default. A smaller
instance confirms that each read reaches the table-select fold.

| Version | Walk seconds | Peak MiB |
| --- | ---: | ---: |
| Before the table-select fold | 0.143 | 69 |
| Initial table-select fold | 37.146 | 2105 |
| Revised cache and conversion | 0.411 | 76 |

The array is collected once across all 200 index terms. The mixed-entry path
builds one base arm per read while preserving the original select's range test.

## Regression validation

The FAILED twin can read a different stored object. The SUCCESSFUL twin reads
one cached table at two symbolic indices, overwrites one entry, and checks a
third symbolic read against the updated values. The fallback twin captures an
arbitrary entry before constraining it, then checks both the mixed constant
stores and a symbolic overwrite. Its revised SMT retains four range comparisons
and four base subtractions. All three tests pass in the focused run.

Native Clang address/undefined sanitizer runs agree at every index combination:
the safe and fallback twins return, and the failing twin reaches the error for
indices selecting another object. The repeated-read cost probe also passes
native checks at its first, base, and last indices.

Both ctest halves completed within their 295-second caps; quarters were not
needed:

```text
-I 1,,2: 100% tests passed, 0 tests failed out of 2325
Total Test time (real) = 163.66 sec
-I 2,,2: 100% tests passed, 0 tests failed out of 2325
Total Test time (real) = 183.87 sec
```

The halves skipped four and three existing FUTURE/KNOWNBUG tests respectively.
The final full-suite runs of the FAILED, SUCCESSFUL and fallback regressions
passed in 0.40, 0.40 and 0.67 seconds. The focused run also passes all three.


Follow-up issues: disjoint arithmetic (#1540), ite conversion budgets (#1542), and shared-array pointer tables (#1543).
