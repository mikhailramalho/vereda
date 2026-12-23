# Charge state closure for retained facts and projected tuples

Main 105a88515 stopped state closure when a header exposed more than 64
arithmetic facts. A separate 64-key limit suppressed optional proposals
on an error path even when the keys projected to only two distinct tuples.

## Changes

Seed modular differences in the existing key order, grouping by bit width
and symbolic source. Only those groups can have exact initial differences.
Stop seeding once the sparse difference map is full. This removes the
quadratic initial scan without changing which differences survive.
Before creating ranges, check the existing 500,000 saved-fact and 4,096
state limits. The copy and instruction limits are unchanged. Restoring
a fact still consults at most the domain's 32 pairs.

For a potential error path, collect constant columns from the saved keys,
then project in global order and deduplicate. Keep the existing 64-bit
representation and limit the disjunction to 64 distinct tuples. If the
projection is too wide, omit the entire proposal. Any proposal still
requires independent initiation and preservation checks.

## Measurements

A local synthetic 64-bit C loop updates two correlated control fields in
a noinline helper on two possible inputs and increments N independent
unsigned globals. Both builds prove the unreachable bad combination.
Main switches to induction at 65 counters. The patch closes directly
throughout. These are medians of five alternating pairs, using verifier
total time and peak memory.

| N | Main ms | Patch ms | Main MB | Patch MB |
|---:|---:|---:|---:|---:|
| 63 | 11 | 10 | 34 | 34 |
| 64 | 11 | 10 | 34 | 34 |
| 65 | 28 | 10 | 47 | 34 |
| 128 | 38 | 12 | 51 | 34 |
| 256 | 62 | 16 | 59 | 36 |
| 1,024 | 200 | 36 | 101 | 38 |

Direct IR tests check both closure and an error on the second iteration
at 63, 64, 65 and 256 counters. With 65 keys mapping to two tuples the
patch emits one proposal. The same path with 65 distinct tuples still
produces no proposal. Both cases retain the error path.

Replacing the C guard with an error on the final counter reaching two
produced a confirmed violation through replay in 13 ms with 65 counters
and 19 ms with 256. Main timed out at 12 seconds on both.

The local induction and closure suite passed 2,004 tests and skipped 69,
including the 300-second KNOWNBUG list traversal. The direct test also
passed after adding the distinct-tuple control.

Follow-up issues: none.
