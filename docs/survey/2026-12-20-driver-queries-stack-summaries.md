# Driver query attribution and callee stack summaries

The initial heap-summary comparison produced no conclusive verdicts on the fixed
60-driver and 20-heap/list sample. This continuation attributes the resource
failures, then extends the same summaries and PointsTo partitions to captured
callee stack storage. It also fixes exact unwinding of reused stack addresses.

## Query attribution

The optional VEREDA_TRACE_QUERIES diagnostic records backend check phase, serial
and time, base bounds, historical-load callbacks and coverage instructions.
Walk statistics include concrete-object and historical-row counts. Diagnostics
do not select proof rules, budgets or scheduling. Main 513e994cb and the merged
branch adb32175c were replayed with observational instrumentation. The solver's
non-step tag also covers witness construction; driver context distinguishes it.

All 29 driver rows previously classified as lacking a refusal were replayed on
both builds at 120 seconds, 8 GiB and six workers. Eighteen on each build never
enter a step walk. Main stops in six step backend checks, two base checks, one
witness-arrival check, 12 base walks and eight base-solve preparations without a
pending backend check. The branch stops in eight step checks, one base check,
one witness-arrival check, 11 base walks, seven base-solve preparations and one
step walk without a pending backend check. These are distinct costs.

For w83791d, main reproduces a 79.147-second step walk, 303 encoder symbols and
about 2.45 GiB peak. Step backend check one consumes 77.416 seconds. The only base
solve takes about 0.003 seconds at bound one. Four history-load callbacks are
offered, but none advances the base. No accepted history-driven advance occurs
in any of the 29 rows on either build. A few base bounds progress normally or
between inductive retries; they do not advance inside the timed walk.

The w83791d coverage instruction compares a loaded callback to w83791d_remove in
i2c_get_functionality after indirect-call lowering. The pointer flows through
adap->algo->functionality. Main rejects the historical non-null equality; the
merged branch represents its historical arm with an independent Boolean and
uses PointsTo partitions to exclude unrelated sites. The branch's first walk
finishes in 4.194 seconds and reaches a reach_error query, still without a final
verdict at 120 seconds. There is one summary row in each build, with 312 versus
384 total objects at the compared walks.

The other delayed historical observations are localized. Branch rows 7, 36, 42
and 47 reach opaque callees in dma_map_single_attrs, a runtime-idle callback,
and dma_sync_single_for_cpu. Rows 39 and 51 reach atomic RMW in clear_bit or
test_and_set_bit. An expensive coverage-feasibility query can precede the refusal
message. Opaque targets have no body to project; atomic RMW retains its coverage
guard. Loaded-pointer equality and non-atomic volatile accesses rejected by main
are covered by the merged implementation.

The onHistory policy remains. It advances an exact prefix only with a resumable
checkpoint and finite open cuts or a folded continuation. It lets finite builders
complete exact unwinding before solving arbitrary historical combinations; it
is scheduling, not a prefix precondition for summaries. Removing it cannot help
the zero accepted advances here and would undo the finite-prefix improvement
recorded in the historical-read-base survey.

## Formula costs

Separate maximum-step-one dump-only replays join obligations and disable yield
scheduling. Eighteen base dumps complete on both builds and are byte-identical.
The largest is 282,940,804 bytes: 5,034 SMT declarations, 3,882 array declarations,
59,251 array definitions, 15,229 selects and 60,915 stores. Memory has 346 objects
and zero historical rows. That harness/base cost predates the inductive step.
The w83791d structural step dumps are 1.05 MB on main and 4.59 MB on the branch,
but their coverage differs; formula size is not an equal-query comparison.

Private diagnostic executables also export all 19 selected pending backend
queries from the normal traces, including assumptions, before invoking the
backend. These are diagnostic formulas, not benchmark verdicts. W83791d's exact
main query is 1,585,950 bytes, with 550 SMT declarations, 178 array declarations
or definitions, 3,767 selects and 1,931 stores. Its branch reach_error query is
3,464,481 bytes, with 792 declarations, 218 array terms, 5,782 selects and 2,148
stores. It includes later obligations after the historical comparison is covered.

Row 39's exact queries grow from 82.0 to 152.8 MB with two historical rows on
both builds, as coverage advances to an atomic operation. Row 51's queries are
effectively identical at 4.90 MB. Row 34's base helper queries both have 388
integer division/remainder occurrences and no completed step. Row 32 has zero
historical rows: invariant global loads already prove safety, but fresh-prefix
arrival evidence for source witness annotations delays publication. Witness
checks remain intact. No measurement justifies dropping a necessary havoc or
coverage check, and no semantic Part A optimization is claimed. Backend array
versus arithmetic SAT costs were not isolated.

## Captured callee locals

A captured local has a fresh identity per activation. At the selected caller
header, every descendant activation from an earlier outer iteration has returned.
HeaderWrites collects these sites beside heap sites; havocHeader appends Stack
summary rows with arbitrary contents and permanently dead identities. Existing
site-to-row mapping and #2262 PointsTo partitions select them, retaining the
all-partitions fallback for incomplete targets. There is no second points-to
analysis and no claim that one identity is one historical concrete allocation.

Runtime-sized callee storage is admitted when the alloca is outside the callee's
own loops and executes at most once per call. This includes private runtime-sized
storage. Allocations in the selected frame or descendant loops, stack-save/restore,
recursion, implicit argument storage and synchronization restrictions keep their
admission guards. Historical memsafety observations remain refused: the exact
base still detects access after return rather than proving it safe from a summary.

Concrete fresh identities can occupy reused physical stack extents at arbitrary
aligned offsets and sizes, disjoint from non-stack storage and live stack objects.
Return and lifetime.end expire old identities. Reuse never revives an old pointer;
integer-address decoding selects the newest existing physical match. Exact base
walks track captured lifetimes too, including address-only capture, and enable
reuse after an exposed lifetime expires. Runtime-sized callee storage is tracked
even when private, so it dies at return.

Physical reuse and address visibility are separate. Saved exposed address bits
can reach a private replacement local, so such replacements participate in
address decoding and private field projection is disabled when necessary.
Runtime-sized private storage alone does not expose replacement addresses. Unit
checks cover both cases, interior overlap, live-extent exclusion, distinct IDs,
newest decoding and permanently dead historical Stack rows.

The static-only stage removed 20 of the 21 driver stack-admission blockers. The
remaining task allocates a runtime-sized buffer once per call; the final extension
admits it and reaches an opaque dma_alloc_attrs call. No driver-specific pattern
is used. Simultaneously live loop-owned stack generations remain outside the
permanently-dead earlier-call rule.

## Validation

The 51 paired probe runs include both pointer widths where specified. They give
26 UNKNOWN-to-TRUE proofs, ten UNKNOWN-to-FALSE counterexamples, two corrections
of main's wrong TRUE finite-address proofs, seven retained TRUE and six retained
FALSE. The negative loop-owned fixture retains FALSE on both builds and prevents
extending the dead-callee rule to live generations. Ten new fixtures and the
modified controls cover in-call reads, a live caller, dangling reads, address and
pointer-byte escape, runtime-sized reuse and finite complete unwinding.

All 23 new or modified C sources have host-ABI Clang ASan/UBSan replays: 15 safe
exits, seven defined error-hook exits and one diagnosed stack-use-after-return.
Address-reuse replays disable ASan's fake stack; the dangling replay enables it.
No branch probe produces a wrong verdict. The final 142-check focused run has
no failures, with four existing FUTURE skips, in 33.76 seconds. The full build
passes. The final complete regression halves pass all 4,523 and 4,522 checks in
212.45 and 232.76 seconds. The first half was replayed alone after an outer kill
under concurrent measurement; its native concurrency check passes in 206.51
seconds.
The static-only extension gives no benchmark verdict gains. The final runtime-
size extension gains one valid-memsafety TRUE, ArraysOfVariableLength2; it loses
no correct verdict and produces no wrong verdict. Every access is to the current
allocation within its size, and no expired stack pointer is dereferenced. The
zero-bound VLA is not accessed; this is the task's memory-safety property, not a
full C undefined-behavior claim. All 60 drivers remain resource-limited. Their
first blockers are 36 resource limits with no earlier refusal, 15
recursion guards, four atomic observations, four opaque historical observations
and one formatted-buffer operation. The original stack-admission refusal is no
longer given.

No timeout, admission guard or witness obligation is removed to obtain a proof.

Loop-owned allocations can remain live across backedges. Their generation sizes
and stack-save/restore lifetimes cannot use the dead-earlier-call rule. That
larger mechanism remains under the existing stack-allocation issue.

Follow-up issues: #2261
