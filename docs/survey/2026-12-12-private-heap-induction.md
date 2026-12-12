# Iteration-private allocation in k-induction (#1108, #1440)

## Design and proof boundary

The rescued review identifies the missing bound. A site may have arbitrarily
many live instances. Even a single SSA root can name a whole list through
pointer fields. Counting roots, solver terms or allocations seen in the base
case does not bound that list. Dead objects matter too, through dangling
pointers, integer addresses and reused storage.

For the general case, model a generation by a historical identity or a
disjoint step identity. Historical identities need an unbounded sort or a
proved bound on the closure observed by the entire step and exit. Give each
historical identity symbolic existence, size, base, lifetime, bytes,
initialization and per-byte provenance. Roots include caller frames, globals,
integer provenance and all reachable storage. Use shared maps so aliases
agree, including cycles. Permit null, invalid and dead roots. No assumption
that a load, free or address calculation is valid follows from reachability.
Any restriction of these maps needs initiation and preservation checks.
Step allocations extend the maps at successive new identities, conditional
on success. Distinct live storage must be disjoint, but numeric addresses can
be reused after release. Failure leaves the old heap unchanged.

Check free against existence, heap kind, zero offset and current liveness,
with null a no-op. Update only the selected generation under the path guard.
A second release still sees the dead flag. Dereferences consult lifetime and
extent before access. General conversion must cover deadThrough (#1508),
vacant capacity and live occupants (#1550), and private arrays (#1524) in
merges and rollbacks. No concrete-table shortcut may classify a symbolic
historical identity as live. Cleanup needs a witness for any existing live
generation at each checked exit, including an unreachable one. Memtrack
also needs the transitive reachability relation from the exit roots. Dropping
unreachable allocations would lose exactly those witnesses.

## First implementation decision

Choose a checked bound of zero observable historical loop allocations.
Restrict the whole entry function, including exits, to one loop with scalar
state and private heap traffic. The entry has no previous loop generation.
Check every memory access and pointer use in the IR. An allocation can feed
a null test, guarded scalar accesses and release in the same iteration.
No pointer phi, capture, conversion, pointer store, foreign memory observer
or call into another body can carry a generation across the backedge.
Scalar results can persist through ordinary header havoc. Thus projection
deletes all previous loop objects by induction, even when some leaked.
The property cannot observe leaks. Keep ordinary allocation failure, zeroing,
uninitialized bytes, lifetime checks and releases during the step. Never
infer success from an unchecked dereference. The general historical heap
and leak properties require a separate mechanism beyond this change.

## First milestone implementation and tests

The walker checks one unnested loop in the entry function for unreach-call
or no-overflow. It requires direct constant-size malloc or calloc, integer
loads and stores through that result dominated by the non-null edge, and
only direct free for release. No other storage can be written. The empty
pre-existing write set therefore applies only to the certified loop.
Refuse other properties, nested loops, callee allocation, retained pointers,
GEPs, pointer copies, address observations, foreign writes and realloc.
Ordinary allocation still creates a separate generation per walked call.
Rename the surviving step identities injectively in walk order. Forgotten
objects have no uses and impose no observable address relations. Memory
requires a bounded reservation even for conditional allocations, no fixed
code addresses and no reuse mode, so compacting the step layout does not
remove an allocation choice. Lifetime stores and private arrays belong to
ordinary walked objects. No arbitrary historical dead flags are installed.

Both widths prove the calloc reachability and malloc signed-negation twins
at k=1 and find their fourth-iteration faults in the base. The bounded list
and saved-pointer pairs retain refusal and give SUCCESSFUL and FAILED in
the base. All ten recovered default-property tests still refuse. Clang
ASan and UBSan agree on LP64 and emulated ILP32. Direct ILP32 received
SIGSYS. LeakSanitizer could not scan threads, so separate linker wrappers
confirmed 200 successful allocations and 199 releases at both widths.

## First milestone measurements

The two survey lists contain 220 entries. To respect the local 60-task cap,
I reproduced the 100-task draw with Python random.Random(1591) over sorted
TRUE unreach-call YAMLs and checked every position against the LDV ledger.
I ran all 30 earlier LDV successes and 24 census successes (the four with
allocation refusals plus the first twenty others in ledger order). From each
ledger I also ran the first previously unanswered malloc, calloc and free
case. This deliberately favors regression detection over coverage estimates.
Each binary used Clang 23, the YAML width and property, incremental BMC and
k-induction, two workers and a 60-second KILL deadline including compilation.

| Sample | SUCCESSFUL both | Timeout both | Common seconds bd20445e | Common seconds changed |
|---|---:|---:|---:|---:|
| LDV | 30 | 3 | 6.135 | 8.869 |
| Census | 24 | 3 | 59.749 | 47.744 |

No answer gained or lost and no FAILED or UNKNOWN. All six timeouts
retained their allocation refusal. Only two first refusals changed, both
on census successes. Row 7 (Triplicated) lost the single-loop refusal.
Row 13 (aws_hash_table_clean_up_harness) moved from __vereda_unknown_target
to a varying pointer slot. The change sits on de54bbfea, later than
the main binary measured (bd20445e). Neither change establishes a heap gain. Wall times are
local guides. The next milestone expands the comparison.

Both CTest halves passed with 2,626 runs each, five skips each and no
failures (137.54 s and 136.76 s). All 36 new runs passed.

## Retained generations

Two options are a symbolic heap closed under arbitrary pointer loads, or a
finite projection certified by an audit of every pointer source and sink.
Use the second option. The observation bound is the number R of pointer
phis at the header plus distinct fixed pointer slots, including fields of
zero-initialized globals. Audit the entire entry and suffix, excluding calls
to other bodies. A root starts as null or a pre-loop allocation. The only
ways to produce another base are allocation, selection, phi and loads from
these slots. Only bases may be stored in slots. Address arithmetic is for
access only. In particular a list link can be stored, but a historical link
cannot supply a new base. Reject scalar reads overlapping pointer writes,
including through another site. Hence induction on pointer definitions and
executed stores proves closure even when dangling pointers survive.

At any reachable header, at most R distinct earlier loop generations can
be named. For each distinct allocation size make R representatives in the
ordinary object table. Inject the named generations of that size into them.
Independent root choices over the shared pool, null and entry allocations
include every alias partition. Havoc scalar bytes and the dead flag per
representative, never per alias. Keep entry objects and their original
identities, allowing their lifetimes to have changed. The representatives
are disjoint from subsequent calls by the table's append rule. The same
projection works throughout a step of any length because only roots and
new calls can supply bases. It does not claim that a list has bounded
length. Extra representatives are unobservable except through root choices.
Require layout capacity including those objects and reject address reuse,
integer address observations, realloc and historical leak queries.

The table now refuses identity exhaustion before either reserved provenance
marker can be issued as an object ID. Lifetime havoc updates deadThrough
and the dead array together. The normal state merges and checkpoint replay
preserve both. The entry objects come from dominating allocation calls.
Their bytes cannot be changed by the loop audit and their dead flags are
unconstrained. Only stores through the allocation result dominated by its
successful null check are allowed for heap data. No dereference is taken
as evidence of non-nullness, liveness or sufficient size.

The two unbounded reachability pairs push list nodes and replace a buffer
in a global struct field. The latter starts with a larger entry allocation.
The safe cases require induction and the faulty ones read a value planted
by an earlier iteration. The saved-pointer tests now require an available
step too. The new traversal control requires refusal because head->next
can expose another historical identity. The valid-free pair uses a finite
loop and the base case, since #1650 still excludes this property from the
step. The bad program releases the preceding generation twice. Both widths
pass focused regression tests. Clang 21 ASan and UBSan runs agree on the
host and under i386 emulation, including a double-free diagnostic.

The full vereda label passed in two halves, 2,633 tests each, with five
existing skips per half and no failures (241.30 and 271.95 seconds).
All 50 runs added across both milestones passed.

## Full comparison for retained generations

Used the 100 LDV YAMLs in the order of the seeded survey and the 120
census ledger entries. Both binaries ran with each YAML's width, Clang 23,
unreach-call, incremental BMC and k-induction. Two workers, 60 seconds
including compilation. The unchanged bd20445e baseline reuses the 60 runs
above and adds the remaining 160. The retained build reruns every entry.
Numbers below use one-based positions in the respective survey ledgers.
An absent diagnostic at the deadline does not show step availability.

LDV preserved all 30 answers with no gains. Common-answer time was 6.135 s
on bd20445e and 6.333 s on the change. Main had 69 timeouts and one UNKNOWN
(row 25, gsmi), which became a timeout. None of the 42 original malloc
(27), calloc (12) or free (3) refusals moved past that operation. The new
suffix describes the audit failure. Compared with the published baseline,
two fewer runs reached a malloc diagnostic. Six foreign writes and six
stack allocation refusals gained location details. The other eight changes
in first diagnostic were as follows.

| LDV row | Main | Retained build |
|---|---|---|
| 33 | unknown target 2 | free |
| 34 | none | free |
| 47 | none | malloc |
| 48, 92 | none | stack allocation |
| 53 | foreign instruction root | null or outside write base |
| 54 | unknown target 1 | recursion |
| 95 | none | calloc |

Census preserved 68 answers, gained two and lost none. Main timed out
on 52 tasks and the retained build on 50. Neither gave FAILED or UNKNOWN.
Rows 70 and 86 (minepump_spec4_product51 and minepump_spec1_product63)
went from timeout to induction proofs at k=1. I checked the prepared IR
of both. Neither contains malloc, calloc, realloc or free. These gains
cannot be credited to heap admission. bd20445e predates
de54bbfea. All 16 census allocation or release refusals still named the
same call, including four eventual successes. Row 95 added the stack
allocation site. Rows 7, 78 and 118 no longer printed the single-loop
refusal, and row 13 moved from an unknown target to a varying pointer slot.

| Sample | Main answers | Retained answers | Gained | Lost | Main common seconds | Retained common seconds |
|---|---:|---:|---:|---:|---:|---:|
| LDV | 30 | 30 | 0 | 0 | 6.135 | 6.333 |
| Census | 68 | 70 | 2 | 0 | 169.520 | 132.606 |

No answer was lost, so the change is retained. The times include different
machine loads and are local guides. The heap gains demonstrated here are
the new push and field regressions, both UNKNOWN to SUCCESSFUL at k=1 on
both widths. The full driver samples show no heap-specific gain.

Follow-up issues: #1670 (historical link traversal, callee and nested-loop heaps, realloc, observable reuse and leak checking), #1650.
