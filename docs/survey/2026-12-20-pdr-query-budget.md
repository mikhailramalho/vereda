# PDR credit earned by actual BMC queries

The quadratic-per-bound schedule in 0d2abe8ca accumulated cubic work over a
run. Its finite slices still delayed deep counterexamples substantially. The
replacement funds PDR only from work the BMC base actually performed.

## Accounting contract

Camada's generic solver interface does not expose solver conflict or decision
statistics. This implementation therefore uses the explicitly permitted
portable fallback: one solver-query credit per actual primary BMC query.
There is no multiplier, bound-derived allowance, or time-based method switch.

The incremental solver counts individual assumptions, split paths, and retries
after interruption. The nonincremental solver counts checks, claim searches,
and model-restoring checks. Folded checks earn nothing. Auxiliary forked
queries and induction queries do not fund PDR; ignoring them is conservative.
The returned verdict carries the count. The retained BMC state accumulates it
until the PDR client consumes it, so repeated induction attempts at one base
bound cannot repeatedly earn the same credits.

The PDR engine owns the unspent balance. Every search query requires payment
before it starts. Bookkeeping does not consume query credit. The final
independent certificate reserves all four rechecks before issuing any of them.
A completed propagation round retains unused credit for the next call.
Frames, obligations, literal deletion and propagation positions still resume
exactly as before. PDR cannot answer FALSE; every TRUE still requires bypass
safety, initiation, consecution and error exclusion.

One query is a deterministic work unit, rather than a CPU-time estimate.
Queries can have different costs, so the accounting invariant bounds the
number of PDR queries by funded BMC queries; it does not promise a wall-time
ratio for arbitrary inputs. The requested FALSE comparisons measure that
practical target separately.

## Witness state layout

The source exporter now receives the checked PDR state's actual bit count.
It flattens integer header phis in their existing order, low bit first, and
refuses the entire invariant if the bit counts differ. A debug assertion
records the matching-layout contract after the runtime refusal. Tests cover
matching, one-bit-short and one-bit-long layouts at 8, 16, 32 and 64 bits.

## Regression coverage

Backend-counting tests verify earned credits for folded, individual, split,
interrupted and nonincremental queries. Exhaustive two-bit PDR tests compare
all 256 deterministic maps with explicit reachability while yielding after
every earned credit. The tests independently compare actual PDR query counts
with charged credit, verify carry-over, and ensure certification waits for
four credits.

The reviewed deep wrap, deep post-loop exit and wide-counter programs are
ordinary FALSE regressions. A symbolic-initialization parity case proves
through PDR with earned credit and exports an invariant that independently
replays through induction with PDR disabled. Its source-less IR counterpart
still emits no empty invariant file. All four new C tests also run natively
with address and undefined-behavior sanitizers and finite, defined builtin
input streams.

The earlier correlated safe regression does not finish its relational proof
with 128 earned credits. It now explicitly tests that bounded UNKNOWN result;
its native execution remains safe and direct PDR relation proofs remain in
the engine unit tests. The positive parity regression retains full-tool PDR
proof and witness coverage.

## Measurements

The same 60 hardware rows, four specifically reported hardware FALSE tasks,
and h11/h14/h15 review probes use their original property and data model.
All verifier runs retain the address-space, affinity and concurrency limits.
Two complete ctest halves are split using explicit test indices into bounded
completion chunks; already completed focused checks and the separate native
concurrency check count toward the same complete inventories.

A standalone profiler reads the walker's prepared IR and the exact scalar
interface, drives the same PDR engine, and counts the solver queries needed
for a certified proof of each former hardware gain. It is a scratch diagnostic,
not a production budget override. These measured sufficient counts are not
claims of minimal proof cost. The final report contrasts them with the actual
credits earned in the normal 120-second sample runs. Two initial diagnostic
profiles exceeded 120 seconds; both completed certified proofs on their
300-second diagnostic retries.

The seven FALSE comparisons all return FALSE through BMC within 1.10 times
the matched --no-pdr backend time. h11 reaches its bug at bound 209 and h14
at bound 1001. The complete hardware sample gives 60 TIMEOUT, losing all
eight former TRUE answers with zero wrong verdicts against YAML expectations.
The report lists every lost proof's measured query cost and earned funding.

Both complete ctest inventories contain 8,761 passes and
126 existing skips, with zero CORE skips or remaining failures.
The native concurrency timeout under shared load passes in 224.31 seconds
when retried without other owned verifier/profile processes.

Final per-task measurements, complete ctest accounting, remaining limitations
and the files changed are recorded in REPORT.md.

Follow-up issues: none
