# Only solve base candidates for separate induction steps

## Where the time goes

In #2311 the weekly reference 6fe6edd88 predates 87b5923eb (#1924),
which advances the reachable prefix during inner retries. The reference
proved kinduction_callee_several_inner_safe at depth one with no deeper
base. After 38b59f972 (#2404) distinct inner cuts still advance the base.
On d6a162dec the first exact division query takes it to 2 and two
distinct cuts take it to 4 and 8. The proof still closes at depth one.

With VEREDA_TRACE_QUERIES=1 on ILP32, base queries 5 and 6 check the
error and the outer unwind at 8 in 0.925 and 0.919 seconds. Base query
7 spends another 1.776 seconds checking a candidate at the nested loop
in main. The base reported that loop finished, but only headers with
their own step can retire. The nested header has no such step, so
nothing can consume that result.

Intersect the base completion report with the actual induction headers
before selecting retirement obligations. Keep the ordinary and parallel
base walks, the advance on new cuts and the induction checks over all
candidates. In particular a sequential loop that can retire still needs
evidence for every candidate the proof keeps. The candidate arithmetic
in #2414 is independent of this filter.

## Reproduction

Release with GCC, LLVM 23.1.6 and camada 0.27, CPUs 20–29. Use the RUN
flags in each fixture, the same clang and front end and each binary with
its own models. Single paired runs on a shared host, wall seconds
including compilation of the C input. The older reference used its own
verifier binary from the vereda target. Times at each width show main
and this change.

| kinduction fixture | 32 bits | 64 bits | Result on both |
|---|---:|---:|---|
| callee_several_inner_safe | 5.81 → 4.01 | 5.81 → 4.00 | induction at 1 |
| nested_counter_safe | 1.60 → 0.50 | 1.60 → 0.50 | induction at 1 |
| nested_relational_safe | 2.60 → 2.60 | 2.50 → 2.50 | induction at 1 |
| nested_bounded_early_false | 2.60 → 2.50 | 2.50 → 2.60 | failed at base 128 |
| retry_base_false | 0.40 → 0.40 | 0.40 → 0.40 | failed at base 9 |
| retry_base_safe | 0.30 → 0.30 | 0.30 → 0.30 | base at 1 |

The weekly reference took 1.40 and 1.30 seconds on the first row
with peak RSS near 51 MiB. Main and this change both used about 100 MiB.
The deeper safety and unwind queries remain. The new filter removes
only the redundant candidate solve.

## Separate pointer controls

The imported 64-bit k-induction cases have different causes.

| pointer_write fixture | Reference | Main | Patch | Result |
|---|---:|---:|---:|---|
| store_through_top_fail | 0.50 | 1.00 | 1.00 | failed |
| store_through_top | 16.72 | 12.52 | 12.52 | successful |
| float_launder_fail | 0.30 | 1.10 | 1.10 | failed |

On float_launder_fail the reference rounds the address to exactly
2^64 as a double. The conversion back to unsigned long is out of range,
and the solver can report failure at 1. The final-page reservation in
436e1b19d (#2229) rules out that layout. Main reaches the actual tenth
increment. In a diagnostic build retaining the overflow check but
removing the last-page bound in Memory::belowLastPage, the 2^64 value
and failure at 1 returned in 0.30 seconds. Keep the reservation.

On store_through_top_fail the reference also chose 2^64. Main finds a
different failure at 1. The fresh base FP abstraction from f6c71a41d
(#2034) took 0.62 seconds and the exact retry 0.15 seconds. Disabling
the fresh base abstraction made the exact query itself take 0.65 seconds.
End-to-end, that experiment took 0.90 seconds on the failing case and
15.32 seconds on the safe twin. Keep the existing FP proof path.

CTest selected 1,987 tests with `-R "vereda/kinduction|esbmc-k-induction/"`.
There were 69 skips and 1,918 passes including the incremental unit test
after building its separate executable and rerunning it. Both widths of
the strengthened several-inner test also passed on rerun.

Follow-up issues: #2311.
