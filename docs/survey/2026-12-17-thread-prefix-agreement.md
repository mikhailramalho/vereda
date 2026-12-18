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


Follow-up issues: none
