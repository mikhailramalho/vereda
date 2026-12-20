# Folded walks within logical and retained-state budgets

The former walk-wide allowance counted additional iterations. Fixed-input
computations could exhaust it while every program check folded. The replacement
uses two resource allowances, and neither is an iteration count or a clock.
Exhaustion always leaves the ordinary reachable unwinding obligation and returns
to the existing incremental schedule. It never assumes an exit or drops a
program check, so the allowances affect resources and precision, not soundness.

The logical allowance charges fresh symbols and previously unseen nonconstant
DAG dependencies of continuation guards, header values and logical memory
updates. Nonconstant writes also pay for a retained reference when their
underlying dependencies were already seen. Ordinary stores, pointer object IDs
and offsets, aggregate values, store addresses, guards, atomic RMW and CAS are
observed. Values and addresses are folded under the current facts; guards are
observed without treating their own assumption as new constant information.
Repeated guard dependencies are charged once. Constant values do not consume
this logical allowance. Discarded scalar intermediates remain free: physical
pointer-address calculations can be symbolic before cancelling to a constant
logical value. Traversal saturates at the remaining allowance.

Bulk copies observe source bytes and provenance in the copied known range,
separate object arrays, both addresses, length and guard. The byte-map range
iterator visits matching cells and skips unrelated subtrees; it does not scan
an entire object or iterate over every byte of a large sparse range. Unknown
ranges observe the source memory arrays. Representation growth outside these
logical observations is bounded by the independent storage allowance.

The storage meter counts unique arena entries, including folded constants and
deferred native values, retained lookup-cache records, memory objects, byte-map
allocations, initialization-map allocations, trace references and witness
observations. Canonical lookup indices do not count the same term twice;
independent cache rows and substitution-cache entries do consume allowance. A byte-map allocation
reserves two term slots and a trace step retains four term references. Both
range endpoints count. Map allocation counters are monotone and charge even
nodes later freed by overwriting a snapshot: temporary construction cannot
provide unlimited free work. This conservatively bounds retained nodes as well
as memory construction. A constant store or aggregate copy can therefore spend
storage without creating a nonconstant formula. Zero logical cost alone no
longer authorizes an arbitrarily long extension.

Each loop activation gets a storage allowance of 16 times the configured term
budget times its static instruction count, including nested regions and
transitive defined callees. The static count is cached. This normalization gives
a larger folded body room for its representation while keeping a tiny counter
loop's storage small. A loop's allocation delta includes all work in nested
loops and callees. The snapshot survives suspension and incremental resume;
separate activations start their own accounting. Map construction is scoped to
the active walk: separate induction retries cannot spend an idle base walk's
allowance. Constant computation can thus finish several loops without sharing
an iteration counter. Small exact-count
extensions use the same storage limit and logical meter; their former minimum
one-iteration charge is removed. Explicit loop bounds remain hard caps.

A second, larger retained-state ceiling persists across ordinary incremental
resumptions. Otherwise the driver could bypass a spent extension allowance by
requesting a very large ordinary bound. It is 768 times the configured budget
times a static storage footprint. That footprint counts instructions and, for
writes, the two term slots along a worst-case path through the 128-bit byte map
for every stored byte. Thus memory-writing regions get representation space
without granting a tiny scalar counter the same allowance. Reaching this ceiling
keeps a reachable cut and marks the walk incomplete. Existing program checks
are queried first: an actual error still returns FALSE; otherwise the result is
UNKNOWN with an explicit storage-budget reason. It never becomes a proof or
silently resumes beyond the same ceiling. Explicit unwind runs are unaffected.

Induction's outer, sequential-prefix and exact finite paths check the smaller
retained-graph allowance too. The snapshot persists across step resumptions.
Exhaustion aborts that step as unsupported. The driver releases the retained
step graphs and disables further induction attempts, while ordinary base
checking continues under its independent retained-state ceiling. This matters
for a late out-of-bounds access: stopping the whole run after an auxiliary step
exhaustion lost an error that the base reaches quickly. An aborted or partial
induction graph never counts as a proof. Empty frontiers finish normally. A
parallel step worker reports unavailability rather than claiming a proof. This
prevents a faster walk from moving unlimited memory growth into deeper steps
without suppressing later base counterexamples.

The default term budget is 1,024. The driver's existing bounded-unroll allowance
still caps the shared logical allowance. The storage allowance is independent
of the requested maximum search bound. Its numeric size is only a resource
choice: even an allowance too small to finish a safe computation produces an
unwinding cut, never a proof. No benchmark names, timing thresholds or
property-specific switches select an allowance.

Growth-set keys are walk-local ordinals for memo entries, symbols and native
observations. Native wrappers and deferred slices have stable arena addresses
throughout that lifetime; the identity registry dies with its Terms arena and
is never reused across solver resets. The persistent growth set itself holds
ordinals, rather than raw addresses.

Symbolic header and latch controls remain sticky so path learning does not
turn an originally symbolic trip count into a concrete one. Body exits are
reassessed per visit: initialization can make a later visit fold even if the
first visit could not. Keeping every body exit sticky prevented the fixed-input
hash walk from extending after its initial setup. Both resource meters bound
that reassessment. Statically closed loops, open checks, deferred nondeterministic
summaries, pending lasso queries and the existing induction restrictions retain
their scheduling constraints.

Exact state cycles also return to the normal schedule. Power-of-two checkpoints
retain one guard, header-phi vector, symbol count and memory snapshot. Ordinary
loads and stores are admitted only when data, provenance, known/separate maps,
initialization maps and lifetime arrays match. The cached audit follows defined callees and permits ordinary memory
intrinsics and pure calls, while excluding fresh choices, allocation, external
effects, atomic or volatile accesses and concurrency.
This catches unchanged stores as well as register-only cycles without retaining
all past states. It supplies a reachable cut, not a termination or nontermination
certificate.

Witness header differences keep observations in visit order and use hash
membership instead of the quadratic linear search. Small singleton keys include
the width and value in one word; wider/general keys keep both APInt endpoints.
Ranges up to 32 bits store their ordered endpoint pairs in one word and are
materialized when building proposals. Empty, full and wrapped intervals retain
their exact meaning. Trace flags are packed and field placement reduces a trace
step from 88 to 80 bytes. These representation changes preserve the observations
and witness fields while reducing the memory cost of faster walks.

The auxiliary invariant-candidate query skip is retained. Base execution never
assumes proposed candidates, and candidate obligations are excluded from the
program-property query. With every actual unwinding violation term false, no
failed bound-cut check can be selected, so the call cannot return BoundTooSmall.
Every remaining return path chooses its verdict without reading baseHolds, the
candidate evidence that the omitted queries would populate. The actual program
query and all existing coverage/admission conditions still apply, even when a
program assertion required a solver query instead of syntactic folding. A false
or unchecked candidate therefore cannot change the completed base answer. If
an actual unwinding obligation remains open, candidate checking stays enabled.

Existing fixtures run with the default allowance; none disables extensions.
Only two dedicated new cap fixtures set a budget: three symbolic-memory
ordinary-store/RMW/CAS configurations and two retained-resume/induction
configurations. The constant nested fixtures prove safety
or find an error beyond the former shared iteration limit. Five further default
configurations cover long constant stores, symbolic addresses, guarded stores,
structure copies and array fills. A dedicated cap test checks that ordinary resume ends with the storage-budget
reason. A default-budget late memory-error fixture verifies that base checking survives
induction exhaustion. Native ASan/UBSan runs of all twelve new C configurations agree with
their safety/error expectations. C++ tests cover logical sharing,
literal storage retention and range traversal against an independent map.

The final 60-row sample returns 42 TRUE answers, 17 timeouts and one
out-of-memory UNKNOWN; main timed out on all 60. Every definite answer matches
the task YAML. Both parity halves cover all 8,888 configurations: 8,762 pass,
126 expected non-CORE skips, and no CORE skips. The mock-frontend configuration
harness hit its 30-second limit during the loaded run and passed alone in
12.99 seconds without a code or timeout change. No FUTURE/KNOWNBUG fixture
newly passes. All of main's definite review-probe answers are preserved.
Across the 20 review tasks and 35 probe/property configurations, the largest
final/main ratios are 1.190 for time and 1.105 for peak memory. Cases whose
initial time exceeded 1.20 were rerun as three isolated alternating pairs;
those medians differ by at most 1.035 in time and 1.05 in peak memory.

Final sample, comparison-task, probe and full-suite measurements, including
every answer and time, peak memory, isolated paired repeats and each failure
classification, are recorded in REPORT.md.

Follow-up issues: none
