# Concrete agreement marks for prefix forwarding

This corrects the soundness of the prefix-forwarding change in #2144 after
the local main merge. A byval argument copy initializes a new object only
in ordinary memory. A memcpy provenance tag can initialize a ledger byte
without installing that tag in ordinary memory. Forwarding either read
unconditionally equates different values and can make a real error path
infeasible. Passing the earlier regression suite did not establish the
required agreement invariant.

The initial SC snapshot now records a concrete set of the existing object
ids. Each memory state shares an immutable copy of that set. Semantic
writes outside threadAccess remove the destination object, including copy,
set/fill, byte writes and provenance overrides, ownership changes, lifetime
changes and havoc. An unresolved write clears the set conservatively.
Arbitrary havoc also clears it. Allocations after the snapshot have fresh
ids and stay outside the set, even after ordinary scalar writes.

A threadAccess store preserves the previous set only when its exact data
and provenance bytes are emitted to the event ledger. A copiedProvenance
override prevents that preservation. All other writes use the normal
invalidation path. A prefix load forwards only if its pointer has a
constant object id still in the set. Otherwise it reads fresh SC bytes.
The first spawn or shared RMW still ends forwarding.

At a state join, agreement sets are intersected, independently of branch
guards. Three-way joins use that same intersection through pairwise merging
when sets differ. No symbolic agreement array, per-write lambda, store or
ite is generated. The mark is a walk-time fact, not a solver hypothesis.

## Validation

The five review programs are regressions at both data models. The memcpy
cases require FAILED; the byval cases allow UNKNOWN because their implicit
stack storage still lies outside admission. All five must reject SUCCESSFUL.
Native ASan/UBSan replay reaches the error in all five (exit 42). A unit test
covers new allocations, ordinary stores, copies, fills, byte/provenance
writes, havoc, lifetime changes, unresolved writes and branch intersections.
The initial focused CTest run passed all 17 checks, including the PR's heap
prefix pair. The complete build also passed.

The reference is the exact main parent b3d0a1a5b, built from an archived
source copy with the same LLVM and dependencies. Runs are serial, ILP32,
60 seconds per verifier, with --incremental-bmc and --k-induction and the
selected task property. These are local timing guides, not isolated
BenchExec scores.

| Task | Property | Main | Corrected PR | Result on both |
| --- | --- | ---: | ---: | --- |
| 09-regions_11-arraylist_nr-deref | valid-memsafety | 5.06 s | 4.22 s | FALSE_DEREF |
| 06-symbeq_03-funloop_simple | no-data-race | 1.17 s | 1.16 s | FALSE_DATARACE |


The selection was run in full:

`ctest -R '(sc_|thread|race|pthread|mutex|atomic|cond|key|memcpy|byval)' -j16 --output-on-failure`

It completed all 1,171 checks: 904 passed, 266 skipped, and the native SC
sanitizer aggregate timed out at its 240-second test limit. The CTest
summary was `99% tests passed, 1 tests failed out of 1171` and
`Total Test time (real) = 253.10 sec`.

The native aggregate was rerun alone with no other owned build or verifier
running. It passed: `100% tests passed, 0 tests failed out of 1`;
`Total Test time (real) = 100.59 sec` (98.28 s test execution).
Thus every executed check passed after the isolated rerun. The 266 skipped
checks are not verified. The full inventory outside the regex
was not rerun.


## Address-only forwarding cost correction (2026-12-18)

Scalar prefix substitution changed the SC formula without simplifying later
memory addresses. This made admission SAT queries inside the walk
(`src/walker/walker.cpp:2884`) and final solving more expensive, despite fewer
SC read variables. At bound 3, series3 walk/solve times were 86.14/61.04 s on
main, 168.20/105.70 s before the correction, and 86.39/61.02 s afterwards.
For queue_ok at bound 15 they were 4.67/108.58, 2.96/144.65, and 4.17/109.04 s.

Forwarding now applies to pointer loads only (`src/walker/walker.cpp:1552`).
A pure prefix CFG/direct-callee scan (`src/walker/walker.cpp:415`) stops each
path at a spawn; without a candidate pointer load, no agreement marks or
shadow updates are built. This only restricts an existing optimization;
the agreement invariant and SC encoding are unchanged. It uses no bounds,
resource thresholds or task identifiers.

| Task | Main | Before correction | Corrected | Verdict |
| --- | ---: | ---: | ---: | --- |
| popl20-more-buffer-series3 | 152.32 s | 286.55 s | 152.56 s | FALSE_REACH |
| queue_ok | 131.84 s | 166.32 s | 132.22 s | TRUE |

At bound 1 the corrected SMT is byte-identical to main for both tasks.
Main/before/corrected SC read-byte variable counts are 312/288/312 for
series3 and 60/51/60 for queue_ok. Ranked SC clocks are 216/215/216 and
40/40/40; source selectors are 326/326/326 and 62/62/62. Candidate source-clock
equalities, including initialization, are 1486/1486/1486 and 226/224/226.
These counts use the compressed scheduling clocks and the dumped source
selectors (`src/concurrency/sc.cpp:233`), rather than treating each byte as
an independent scheduling event.

The named no-data-race/list-entry gains remain correct, as do 13 of the 14
additional property checks; the remaining memory-safety run times out on
both the before and corrected branches at 60 seconds. The requested vereda
subset has zero failures (786 checks), and the full suite has zero failures
across four partitions: 7953 passed and 129 skipped, covering all 8082
selected checks once. Imported malloc test 12 passes; 02, 05 and 17 remain
UNKNOWN on both supplied main and this branch, failing their unchanged
EXPECT lines. No storage-admission changes were attempted.

Follow-up issues: none
