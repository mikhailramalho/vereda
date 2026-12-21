# Observed address order and deferred stack layout

PR #2301 was merged with main at bf25f29b1, followed by the guard-anchor repair
33cae34d5. Rebuilding that revision reproduces the reported digitv slowdown for
valid-memsafety. The exact requested unreach-call property instead succeeds
before BMC on all three supplied versions: invariant global loads exclude all
error calls. Both properties were measured; they must not be conflated.

## What the formulas add

The comparison uses main d2f9b7e95 (the supplied build one commit beyond
1b66baf41), pre-merge eeabb298b, and rebuilt 33cae34d5. Dump-only uses k=1 with
the same frontend, 64-bit data model and property files as the timed runs.

| Property / version | Bytes | Asserts | or | equality | and | other |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| unreach-call / main | 844987 | 132 | 48 | 48 | 26 | 10 not |
| unreach-call / pre-merge | 842944 | 142 | 48 | 48 | 36 | 10 not |
| unreach-call / merged | 844987 | 132 | 48 | 48 | 26 | 10 not |
| unreach-call / final | 839787 | 132 | 48 | 48 | 26 | 10 not |
| valid-memsafety / main | 3011276 | 202 | 47 | 128 | 26 | 1 let |
| valid-memsafety / pre-merge | 3049981 | 652 | 487 | 128 | 36 | 1 let |
| valid-memsafety / merged | 3044494 | 562 | 407 | 128 | 26 | 1 let |
| valid-memsafety / final | 3039643 | 562 | 407 | 128 | 26 | 1 let |

The unreach-call main and merged base dumps are byte-identical. Memsafety has
261 declared symbols (271 before merging), 86 array symbols, 12,893 select occurrences and 2,370 store occurrences in all
three dumps. Base symbols fall from 61 before merging to 51; the branch reports
79 objects, no historical objects and 51 encoder symbols. Merged does not create
a second memory state or more array terms. Its 360 additional disjunctions over
main are the deferred stack-pair constraints, flushed for the complete SMT dump;
the pre-merge version has 440 such pairs and ten extra base layout assertions.

There is no fresh observed-object pair assertion in main's digitv base dump.
The merge does introduce 51 assertions containing the new upper-page bound,
compared with zero before merging, and materializes ten fewer base symbols.
Thus an explosion of observed-order pair constraints is not established here.
The existing bounds are retained; they must not be weakened to recover timing.

The expensive part is absent from this dump comparison: the branch adds an
ordered-placement condition as an internal checkSatAssuming argument, after
building the formula. Under the merged layout encoding, this condition
forces an additional order across the placed extents.
A trace spends 11.098 seconds in the ordered SAT query, then 0.012 seconds
validating 360 pairs, with zero violated pairs. No complementary query runs.
Thus this regression is not caused by repeated model-refinement rounds.

## Change

Remove the ordered/complementary case split, its placement accumulator, checkpoint
fields and combined-core override. The ordinary query now goes straight through
the existing layout model validator. This removes a query search restriction,
not a program layout constraint. SAT still requires a complete valid layout;
every violated pending separation is asserted and the original assumptions are
retried. UNSAT of the relaxation remains a sound proof. Refusal checks, physical
reuse, lifetime snapshots, private replacement visibility and PointsTo partitions
are unchanged. Model validation still preserves assumptions and the shared retry
timeout; native assumption cores no longer contain an internal layout case.

The no-split-only checkpoint retained the merged assertion and array counts;
its small serialization difference was definition ordering. The final guard
rewrite below additionally simplifies the arithmetic while preserving all rows
and pairs.

The final fix also rewrites the last-page guard as remaining capacity. For
unsigned b, n and T: no-overflow(b+n) && b+n <= T is equivalent to
n <= T && b <= T-n. The first conjunct prevents subtraction underflow; the
second implies that the mathematical sum is at most T, hence cannot overflow.
For constant extents, T-n folds to a constant and leaves one base comparison.
This retains the error-page exclusion for every size, including zero and
oversized values, and remains guarded by the allocation's existence predicate.

The final dumps contain zero bvuaddo terms, versus 51 after merging (61 before
merging). Memsafety is 3039643 bytes, 562 assertions: 360 guarded stack pairs,
51 layout/alignment assertions, 49 base-table equalities, 79 size-table equalities,
22 pointer-domain guards and one joined-check assertion. It still has 86 array
symbols, 12893 selects and 2370 stores. Unreach-call is 839787 bytes and retains
132 assertions of the same kinds. No object, row, read value or memory havoc
partition is discarded to get this result.

New memory_addresses unit cases check 32/64-bit ordinary and observed placements,
zero and symbolic extents, the exact top boundary and its successor, wrapping
sizes, and inactive oversized allocations. The complete unit also passed in a
fresh-linked scratch build before the final build. No verifier executable was
copied; its library models remained adjacent in that scratch build.

| Version | Wall seconds, runs 1 / 2 | Solve seconds, runs 1 / 2 | Peak MB, runs 1 / 2 |
| --- | --- | --- | --- |
| main d2f9b7e95 | 4.25 / 4.50 | 2.549 / 2.716 | 334 / 334 |
| pre-merge eeabb298b | 9.85 / 8.46 | 7.050 / 5.546 | 373 / 374 |
| final branch | 5.10 / 4.95 | 2.504 / 2.724 | 310 / 310 |

All six memsafety runs return FALSE_DEREF. Final solve memory is 304 MB;
total peak is 310 MB. Shared-machine wall times remain guides. Pre-merge varied
from 5.36/5.60 seconds in the earlier quiet run to the values above; no run is
omitted from the retained logs. The final branch solve time now matches main.

Exact requested unreach-call pairs: main 0.668/0.650 seconds; pre 0.626/0.660 seconds; fix 0.659/0.692 seconds; all six return TRUE by invariant-global-load exclusion before BMC.

## What callee-capture guards now

The anchor was introduced by e0d173546 (private callee allocation admission,
#1443). Originally removing its capture check wrongly proved the saved-address
counterexample. Captured callee allocation admission and exact base reuse now
find that counterexample regardless of this mutation, so that example no longer
isolates the guard.

The same privateLocal predicate still controls the exception for llvm.va_start,
llvm.va_end and llvm.va_copy. Admitting captured ordinary storage does not remove
that private-va-list boundary for ABI state. The replacement regression captures
a callee's va_list in a global. Baseline explicitly refuses llvm.va_start; the
mutation classifies the captured static local as private and loses that refusal.
The program is deliberately safe: this is a refusal test, not a claimed false
proof. Both pointer widths exercise the boundary. The manifest retains its row,
points to the new source and pins UNKNOWN as the baseline.

The complete check-guard-mutation target passes: 20 mutations in 112.946 seconds,
zero unnoticed or invalid. Callee-capture changes UNKNOWN to SUCCESSFUL at both
widths; its false_proof flag is false because this is explicitly a lost-refusal
regression on a safe program.

## Validation

The final all-label CTest inventory covers 15,659 cases, zero failures and
zero CORE skips. Eight regular parts cover 15,657 cases; a ninth part runs the
two existing resource-limited imports separately. Expected skips total 2672
(2612 FUTURE, 60 KNOWNBUG). All parts finish within 295 seconds.
The two isolated cases, github_939 and is_pointer_invariant_list, use a scratch
manifest with a 240-second harness budget and remain timeout skips; no tracked
mode or CORE timeout is changed, and no program verdict is claimed for them.

The focused 144-case suite and all 24 gain RUNs pass. ArraysOfVariableLength2
retains valid-memsafety TRUE at 32 bits by k-induction at bound 1. All seven
selected independent review probes agree at both widths, including address reuse
FALSE, alloca revival TRUE and dangling-after-return FALSE. Native Clang address
and undefined-behavior sanitizers accept the new captured-va_list program over
four iterations; leak detection is disabled because this sandbox prevents the
LeakSanitizer attachment. Native testing covers the host ABI.

The extended memory-address unit checks both widths and observation modes at the
exact legal endpoint and just beyond it, including zero/symbolic sizes, wrapping
sizes and inactive objects. Full summary lines and the three unrelated driver
resource comparisons are recorded in REPORT.md. The three driver outcomes remain
resource limits on the branch as on main; no repair of their upstream order cost
is claimed here.

No new points-to analysis, address pinning, time-dependent proof switch or
property-specific layout rule is added. The known main regressions on the other
three named drivers are measured without expanding this change into their repair.

Follow-up issues: none
