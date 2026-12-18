# Mixed-width fields from register updates

The comparison producer introduced for #1638 needs an equality comparison in
the prepared loop. Register updates can supply the same operands when the
property only computes an order test. This change pairs integer header PHIs
on a common back edge and proposes an equality when one update is a bounded
projection of the other. Projections include truncation, zero/sign extension,
constant shifts, masks and XOR. Matching select updates also supply either
polarity of a Boolean validity register updated from their shared condition.
Merge PHIs supply bounded alternative update sources. State-only branch
predicates supply additional guarded variants. The copied projection is evaluated
over the arrival registers through private input bindings, never over a fresh
nondeterministic input. Private leaves keep synthesized users out of the program
use lists. Distinct descriptions keep guarded variants through deduplication.
Detached instructions have shared ownership and release references before
destruction.

The producer examines at most 4096 mixed-width edge pairs and emits at most
64 claims per header. Projection depth is limited to six; the existing
expression validator additionally limits DAG size. These limits only restrict
proposals. Every claim uses the existing initiation and preservation checks;
no update match is an assumed invariant. Ordinary scalar candidates still run
first, and this producer runs on the additional-candidate retry.

The unsigned order regression has no explicit equality comparison for the
needed field relation. Its failing companion changes the byte update by one.
A third regression requires a Boolean validity guard. All new tests are also
compiled and exercised natively with address and undefined behavior sanitizers.
Leak detection is disabled because LeakSanitizer could not trace the process;
this does not disable address or undefined behavior checking.

The earlier [cross-width survey](2026-12-12-cross-width-relations.md) proves
that arbitrary binary register facts cannot eliminate the seven recorded
hardware witnesses. Guarded updates can express a third register but do not
constitute a complete invariant domain for those machines.

The three targeted regressions pass: both safe tests change from UNKNOWN on
main to induction proofs at k=1; the altered update remains FAILED.
The needed equality does not occur as an explicit prepared-loop comparison.

The seven hardware tasks use the reachability property, LP64, Clang 23,
`--incremental-bmc --k-induction --max-k-step 1`, and a 60-second wall limit
including compilation, following the BenchExec options. Runs use an 8 GiB
address-space cap and at most three benchmark processes. Each run has a private
temporary root to prevent cross-process-namespace stale-directory cleanup.
Other test runs shared the host, so times are guides only.
The comparison binary is main at ce445bb6.

| Task | Before | After |
| --- | --- | --- |
| cal97 | timeout, 60 s | timeout, 60 s |
| cal122 | timeout, 60 s | timeout, 60 s |
| cal136 | timeout, 60 s | timeout, 60 s |
| cal137 | timeout, 60 s | timeout, 60 s |
| cal80 | timeout, 60 s | timeout, 60 s |
| cambridge.3.prop1-func-interl | UNKNOWN, 10.15 s | UNKNOWN, 8.56 s |
| needham.2.prop3-back-serstep | UNKNOWN, 12.24 s | UNKNOWN, 9.71 s |

None of the seven gains a proof. This bounded producer closes the mechanism
asked for in #2039 by proving new indirect-property regressions; it does not
close the larger invariant problem discussed in #1638.

Both alternating ctest slices reached the explicit 295-second outer
limit, after completing 1747 and 1657 tests respectively. The targeted new
regressions all pass; the capped slices are partial coverage, not a full-suite
pass. Cross-namespace temporary cleanup caused missing-file unit failures;
three of those units pass when rerun with an isolated temporary root. A final
isolated rerun of the seven remaining failed or timed-out units also passes
all seven, including the native sequential-consistency and libm checks.

Follow-up issues: none
