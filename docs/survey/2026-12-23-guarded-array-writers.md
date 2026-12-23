# Selecting the last enabled array writer

The existing contiguous tile, opposing runs, moving frontier and ordinary
output plans already identify the iteration supplying a cell. Separate
that choice and the data replacement predicate from binding the value.
The memory layer still decides when to write integer provenance. A lane
that copies itself can preserve data and overwrite provenance.

## Guarded streams

Try a new plan when those frame proofs fail. For each store, sample its
offset at indices zero and one to propose a base and a signed stride.
For a queried byte offset, take the unsigned quotient of the directed
distance from the base by the stride magnitude. The proof obligation
is that every enabled store at iteration k reaches the chosen object
at an aligned offset and has an inverse returning k at that offset.
All arithmetic uses the actual bit widths. A branch can fix the index
and erase a store's stride, so another inverse can cover that store if
the same obligation holds. The samples alone never justify a summary.

Every actual writer is therefore among the candidates. At each candidate
in the trip range, substitute its iteration and the target offset into the
representative's guarded address matches. This removes false hits from
holes and skipped writes. Choose the greatest enabled iteration. The
representative already resolves ties in execution order. No match leaves
the original data and provenance intact. The original walk still checks
every access and assertion, including those preceding overwritten stores.

The new plan requires one flat output with aligned, equal-sized power-of-two
cells of at least two bytes, so its whole address period fits the count.
It excludes filtered inputs and rejects any possible read of the output.
Existing proofs for recurrences, copies and modular tiles remain available.
An unproved inverse or unresolved dependency keeps the ordinary fallback.

## Measurements

The control is main 15dde411, with the periodic update and nested retry
changes. Both builds used the same Release configuration. The 95 rows
from the array-invariants brief ran with incremental BMC and k-induction,
60 seconds and 4 GiB per row, eight workers, alternating build order.
Rows include compilation. Times are summed wall seconds for the corpus
and elapsed seconds for the focused array, summary and tile CTests.

| Build | Correct | Wrong | Timeouts | Corpus s | Tests passed | Skips | Tests s |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Main | 91 | 0 | 4 | 348.81 | 453 | 10 | 33.35 |
| Guarded writers | 91 | 0 | 4 | 353.23 | 461 | 10 | 30.12 |

Both builds found the expected failure in condnf. The three
array_init_var_plus_ind cases and array_tiling_poly6 still timed out.
The new plan adds coverage beyond this corpus. Concurrent local load
makes the timing differences unsuitable for a speedup claim.

In a separate differential run, 40 generated programs used 64 initialized
cells, two overlapping strides of one to four cells, forward and reverse
traversal, guarded holes and same-iteration overwrites. Half deliberately
asserted a wrong cell value. At both -m32 and -m64 all 80 runs summarized
at unwind one and agreed with explicit walks using
--no-summarize-array-loops. The checked-in controls also test symbolic
skips, a guard-fixed index, preservation of unwritten data, and a failing
check before an overwritten store.

Follow-up issues: none
