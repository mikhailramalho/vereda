# Historical heap summaries using PointsTo partitions

The existing inductive header reserves one identity per earlier allocation
site. Each identity denotes arbitrarily many live or dangling generations.
Scalar historical loads return independent values; pointer loads include
historical identities, pre-loop objects and allocations made in the step.
A write through one summarized alias cannot constrain a subsequent historical
read. This is a weak update with the full value domain: it includes the
initial arbitrary contents and every value written, sacrificing correlations.

## Integration of #2262

This change incorporates `origin/feat/15-points-to-kinduction` at `8b160caec`.
It takes the PointsTo-guided header write sets, historical-site tracking,
complete-target exclusion and transitive opaque-call checks, public library
allocation-site identities, non-capturing library admission, concrete-only
historical free handling, volatile access coverage, and their regression tests.
The underlying PointsTo and static race implementation is already present on
`origin/main` at `513e994c`. Conflict resolution retains that implementation
exactly, including exact singleton facts and mutex-field protection checks.
Atomic access guards remain in place. No second points-to layer is added.

Header rows and `historySites` are appended in the same order. Bulk reads use
`PointsTo::targets` from the same analysis used by header writes: a complete
set selects matching historical allocation-site partitions; an incomplete set,
invalid analysis or missing row association selects every historical row.
Row associations are truncated with memory checkpoints. An unknown target is
never treated as an empty target set. Opaque calls retain their escape and
stored-edge closure checks.

## Covered observations

Before a historical source is copied, the memory layer refreshes the selected
summary rows using the existing header havoc. Fresh data and provenance arrays
include all concrete objects and historical identities, including private
objects. Ordinary memcpy/memmove encoding transfers those bytes and tags to
the destination. Each invocation can reproduce the contents of the concrete
source generation independently. A later bulk read refreshes again, so a
previous store cannot overwrite another generation's abstract contents.
Memset and bulk destinations are covered because later scalar reads forget
contents and later bulk reads refresh them. Concrete objects keep ordinary
updates. Unsupported lengths and operations retain their refusal.

Non-null pointer equality involving history gets an independent Boolean when
the PointsTo partitions may include history. Equality of a site tag and offset
cannot distinguish generations. Concrete-only comparisons and comparisons
against literal null keep their ordinary encoding. Ordered comparisons keep
the existing address abstraction. Every concrete execution can choose each
new Boolean to match its outcome. Inconsistent repeated observations add
executions and may lose a proof, but do not exclude a concrete execution.

Historical free uses #2262's concrete-only guard. Releasing one generation
must not release every generation sharing its tag. Header lifetimes and
address reuse are arbitrary already, and summary identities reserve no
concrete address space. This supplies no per-generation lifetime proof.
Volatile non-atomic scalar accesses use the existing arbitrary historical
value domain in a sequential walk. Threads, lifetime properties and atomic
observations retain their coverage guards.

The ESBMC changes `333d07cc8a` and `e20b66b9d1` motivate havocking storage
reached through loop-written pointers without pinning them to entry targets.
No ESBMC code is copied, no entry-target restriction is introduced, and
unknown pointers are never interpreted as an empty may-write set.

## Controls and limits

The comparison, copy, free and volatile-read safe probes change from UNKNOWN
to TRUE at bound one. The copy carries a pointer field that is subsequently
dereferenced; volatile byte counts preserve the bulk operation through LLVM
scalar replacement. Delayed-error controls retain multiple live generations
from one site, write through an old alias, copy again after that write, and
release an allocation from an earlier iteration. All remain FALSE.

The existing heap-field and linked-list safe regressions now prove at one
and are promoted. Their hypotheses cover arbitrary older reads; the next
iteration observes the fresh predecessor initialized in the hypothesis
iteration. List cleanup can release historical objects without a coverage
refusal. A shared-allocation-helper control also retains a pre-loop object while the
loop allocates at the same site; it remains FALSE on both widths, guarding
against preserving the pre-loop object accidentally. Caller-frame and
recursion safeguards from #2262 remain conservative;
their false controls still fail and their FUTURE safe controls remain UNKNOWN.

All 26 imported and local probe programs passed native 64-bit clang ASan/UBSan
replay with twelve nondeterministic loop opportunities: safe programs exit
zero and false programs reach the error hook (exit 42), without sanitizer
diagnostics. Leak checking is disabled for retained lists. The reuse control requires equal integer addresses across free/malloc; native
replay with ASan quarantine disabled reaches its error, demonstrating actual
address reuse.

Captured loop stack allocations remain refused. As documented by #2262,
simply giving them historical tags can prove the callee-local-address false
control incorrectly because concrete stack addresses do not yet model slot
reuse. They need stack-slot reuse and frame-expiration coverage first.
Memory-safety properties retain per-generation extent/lifetime refusals;
arbitrary heap contents alone cannot prove them.

## Measurements

SV-Benchmarks `eb5dbd4c217`, baseline `origin/main` at `513e994c`, LLVM 23.1.6.
The seeded sample uses `random.Random(1440)`: 60 driver/unreach-call rows from
`gap-best.tsv`, then 20 rows from Heap/LinkedLists. The driver labels comprise
54 true and six false; the other group has 19 true and one false, with 17
valid-memsafety and three unreach-call properties. Both binaries use each YAML
data model, --k-induction and the property file, a 120-second kill timeout and
an 8 GiB address-space cap. Binaries retain their adjacent 32/64-bit models.
The first 139 completed runs used CPUs 32–55 with eight workers; after the user
changed limits, remaining runs used CPUs 32–47 with six workers. Times are
shared-machine guides. Temporary directories are isolated per run.

| Group | Tasks | Main timeout / OOM | Change timeout / OOM | Gained / lost / wrong |
| --- | ---: | --- | --- | --- |
| Linux drivers | 60 | 54 / 6 | 53 / 7 | 0 / 0 / 0 |
| Heap/LinkedLists | 20 | 20 / 0 | 20 / 0 | 0 / 0 / 0 |

There is no benchmark verdict gain in this sample and no wrong result on either
binary. One enic driver changes from timeout to OOM. All other resource outcomes
agree; there are no unexpected early kills. The new TRUE results are regression
proofs, not measured recoveries of the broad driver gap.

First reported driver blockers: 21 captured stack allocations, eight recursion
admissions, two historical observations, and 29 cases with no explicit refusal
before a walk/solve or memory limit. The two historical observations are atomic
RMW in `set_bit` and a call in `ldv_usb_instance_pre_3_10`; their guards stay in
place. Heap/LinkedLists has 15 historical refusals for valid-memsafety, one stack
admission, and four cases without an explicit refusal. No uniform initialized
field predicate or per-generation lifetime fact is inferred. Budget exhaustion
alone does not identify a numeric root cause. The review report gives every
task's first reported remaining blocker.

The final focused run passes 55 checks (four expected FUTURE skips). Both full
CTest halves ran: 4,512 and 4,511 cases. The first initially flagged the old
UNKNOWN expectation for a volatile-slot termination test and a native SC replay
240-second timeout under 24-way load. PointsTo proves the pointer slot unchanged
and its inner loop unreachable, so the test now correctly expects TRUE at both
widths; native sanitizer replay exits zero and its false control still rejects
TRUE. Both corrected runs pass. The native SC test passes in isolation in
201.83 seconds. The second full half passes without failures. No guard or
timeout was relaxed. The added shared-allocation-site control and tightened
address-reuse control pass again in the final focused run.

Follow-up issues: #2261
