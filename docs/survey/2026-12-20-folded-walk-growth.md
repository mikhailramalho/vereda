# Folded loop extensions and retained state

The former walk-wide allowance counted extra iterations. The replacement uses
logical growth and retained-state allowances. Both decide whether to extend a
loop past the currently scheduled bound. Neither can end ordinary base
unrolling, mark the base incomplete, assume an exit, or drop a program check.
When an allowance runs out, the existing reachable unwinding obligation and
checkpoint return control to the incremental schedule. Later scheduled bounds
can still reach a deep counterexample or complete the walk.

This corrects the persistent base-storage ceiling in fcd43a054. That ceiling
returned UNKNOWN before an ordinary bound could reach a late error. It is
removed entirely, rather than enlarged or exempting particular programs. The
million-iteration retained-cap fixture now expects TRUE with and without
induction. A separate late-error fixture checks that a spent extension budget
still allows a later scheduled FALSE answer. Its smaller configured allowance
keeps the CI counterexample below the existing output-file limit; the review's
default-budget 700,000-iteration error is checked separately.

The shared logical allowance charges new nonconstant DAG dependencies and
retained nonconstant observations. Repeated uses can cost a reference even when
the dependency was seen already. Store values, pointer object IDs and offsets,
store addresses, guards, aggregate values, atomic RMW and CAS are observed.
Values and addresses fold under current facts; a guard is observed without
assuming itself. Copied source bytes/provenance, separate arrays, addresses,
length and guard are included. Sparse byte-map range traversal skips unrelated
subtrees and does not scan every byte of a large sparse copy.

Fresh symbols are charged once by the creation-count delta. DAG observation
therefore skips a newly seen symbol's second charge; repeated retained uses
still count. Existing entry guards and header values seed the dependency set
as the baseline, without spending extension allowance on their old subgraphs.
These details matter at small configured search bounds: the original short
inner-loop and finished-prefix fixtures must finish without bypassing the
inductive mechanisms they test. Literals remain free in this logical meter.
The driver's bounded-unroll setting enables/caps the shared logical allowance,
whose default maximum is 1,024. Zero disables extensions.

The independent storage meter includes unique term arenas and independent cache
records, memory objects, trace references, witness observations and live map
nodes. A map node increments its counter at construction and decrements it at
destruction. Shared nodes count once, including those held by snapshots; freed
construction paths count zero. Byte maps reserve two term/reference slots per
node; term and initialization maps reserve one. Four trace references and both
range endpoints count. Unlike the previous cumulative allocation counter, this
measures retained state rather than allocation work. Other retained walks'
live maps are included conservatively in the process-wide map component.
A suspension does not treat another walk's activity as executed instructions.

An activation's storage allowance is 32 times the configured term budget times
the largest observed span of its own executed instructions, with a minimum
footprint of one. Instructions in a child loop belong only to that child's
activation. Loop-free callees credit their nearest enclosing caller loop;
unvisited switch arms and other unvisited callee blocks supply no allowance.
Header resumption starts a new observation span. This replaces both transitive
static callee-size normalization and inclusive dynamic instruction counts.
A small body calling a large switch, or repeatedly executing a large inner
loop, cannot buy an allowance proportional to that unrelated work.

Each bound also has one retained-growth origin and one shared allowance,
using the largest exclusive footprint observed at that bound. Footprints are
neither summed nor multiplied by nesting depth, activation count or child
trip counts. Every extension must pass both its local retained-growth limit
and this shared limit. The local delta includes retained state from children,
so a small parent cannot borrow its large child's footprint. Re-entering a
child does not refill the shared allowance. Ordinary scheduled work also
consumes that window; exhaustion can only decline extensions. One actual
iteration may cross the ceiling, as it can during ordinary bounded execution;
the next backedge then cuts normally. The coefficient converts instruction
work to retained records, rather than imposing a byte, iteration or time cap.
It leaves room for operand, result, trace and persistent-map records, including
the fixed-input hash walks. Explicit bounds retain their ordinary meaning.
A small exact count uses both resource meters, without a minimum iteration
charge. No elapsed-time test selects an allowance or verification strategy.

Induction's outer, sequential-prefix and exact finite paths bound newly
retained graph growth too. Starting counts reset when a reused step advances
to a new k, so storage accumulated at earlier k values is its baseline rather
than charged again. Same-k resumptions retain their accounting. Exhaustion
aborts the auxiliary step; the driver releases retained step graphs, disables
further induction attempts and continues ordinary base checks. An aborted or
partial step never proves the property. A parallel step worker reports
unavailability rather than claiming a proof. This preserves late base
counterexamples while bounding an individual speculative step.

Growth-set identities are walk-local ordinals for memo entries, symbols and
native observations. Native wrappers/deferred slices have stable arena
addresses over that lifetime; their registry dies with its Terms arena. The
persistent seen set holds ordinals. Symbolic header/latch controls remain sticky;
body exits can settle after initialization. Exact state-cycle checkpoints
include guards, header values, symbol counts, data/provenance, known/separate
maps, initialization maps and lifetime arrays. Audits exclude fresh choices,
allocation, opaque effects, atomics, volatile accesses and concurrency. A cycle
returns to the normal schedule with a reachable cut; it is not a proof.

Witness difference membership uses hashing rather than a linear search.
Small singleton keys include width and value; wider/general observations keep
both APInt endpoints. Ordered endpoint pairs up to 32 bits occupy one word and
are materialized for proposals. Empty, full, wrapped and wide intervals retain
their meaning. Trace flags/field placement reduce a step from 88 to 80 bytes.
Unit tests cover these round trips, shared-map lifetime and transient snapshot
churn, literal storage, DAG sharing and separately charged symbols.

The auxiliary invariant-query skip remains sound. Base execution assumes no
proposed candidate, and candidates are excluded from the program-property
query. When every actual unwinding violation term is false, no failed bound
cut can be selected. Every remaining verdict path ignores baseHolds, the
candidate evidence those omitted queries would populate. The actual program
query and coverage/admission conditions still apply. If an actual unwinding
obligation is open, candidate checking stays enabled. A false or unchecked
candidate cannot change a completed base answer.

Regression fixtures retain their mechanisms with symbolic exits instead of
blanket budget opt-outs. Guard mutations must still reach the inductive step;
witness fixtures still import and reject the deliberately false candidates;
shared/repeated headers and folded inner loops retain their original checks.
The finished-prefix test still checks kept candidate evidence. The four
incremental-exit fixtures require resumption. Their exact counter relations
cover newly introduced early exits as well as all original executions; the
unsafe twin fails only after two body visits. A nondeterministic delay of the
outer increment preserves the nested-safe fixture's exact final outer value.
Witness source locations were updated with the declarations. The closed twin
still requires 200 visits without a second bound. Only three dedicated budget
fixtures set a budget; ordinary fixtures use the default.

The scalar mono-crafted counter is a different retention source: it has no
nested loop, and ordinary base execution can reach ten million states after
an inconclusive first step. Aborting that schedule would reintroduce the lost
late counterexamples. Instead, the existing conditional-candidate mechanism
now proposes the two affine pieces of a thresholded unit counter: for a counter
starting at zero and a second counter starting at a positive constant T,
propose z = T before
x reaches T, and z - x = 0 afterwards. Both entry and full preservation,
including the threshold crossing and integer wrap, are checked by the existing
candidate gate. The detection only suggests hypotheses; it assumes no relation
from the source syntax. Reversed updates are rejected by the false companion
fixture. Header-PHI guard operands are read from the same Arrival as the
candidate expression, rather than a later encoder binding. Fresh/resumed-step
unit cases cover entry rejection, preservation and wrap rejection, in entry
and callee loops. Applicability controls accept own-header guards while still
rejecting body-PHI guards. Source invariant rendering supports these same header guards.

The four bounded unsafe fixtures now admit nondeterministic exits and still
require an inductive step before finding their original errors. Their bounds
allow the necessary ordinary unsafe prefix. The two atomic safe fixtures also
have nondeterministic exits. A load guard that is redundant on every reachable
prefix bounds arbitrary atomic state in their induction steps; the original
atomic operations and error checks remain. They require proof by induction.
The thread setup fixture still creates exactly three workers, using a symbolic
trip count constrained to three, and again requires a bound beyond one.
The load-only nested regression retains its inner computation and checks a
suffix property; the extension meter must return control to induction instead
of retaining millions of outer states. Only the three dedicated budget
fixtures configure a budget; no ordinary test opts out.

The final 60-row repeat preserves all 42 TRUE answers, with 12 timeouts and
six address-space out-of-memory UNKNOWN results; no definite YAML answer is
wrong. The load-only 256/4096-entry probes now return TRUE in paired checks at
0.359/0.512 seconds and 47/57 MiB. The independent check of the committed
revision had measured 14.3 seconds and 1.13 GB for the first, and out of memory
at 7.85 GB for the second. Their bounded-prefix overhead relative to main is
about 0.10/0.26 seconds. The scalar mono-crafted task now proves TRUE at k = 1
in 0.362 seconds and 52 MiB, instead of retaining ten million base states. The
previous revision used 51.5 seconds and 6.0 GB; fresh main times out
at 120 seconds.

All 48 review probe C files, covering 50 property configurations, ran against
main and final with 120 s and 8 GB limits. No definite main verdict is lost or
contradicted. Paired checks without CTest load keep the four long probes
p36/p39/p40/p42 within 1.2 times main's elapsed time, with lower peak memory.
The 600/3,000-case switch probes have median times 0.412/1.336 seconds against
main's 0.412/1.540, with comparable memory. The new positive-threshold fixture
improves from UNKNOWN to TRUE at k = 1; its reversed-update companion remains
FALSE and rejects incorrect candidates. The nested-load fixture is TRUE on
both main and final. No ordinary-storage abort is introduced to reduce work.

Both final CTest parity halves cover 8,892 unique configurations: 8,766 pass and
126 expected non-CORE cases skip, with zero failures or CORE skips. Both
header-guard unit contracts now exercise supported guards while retaining
malformed-guard rejection; the original non-PHI dominance rejection is kept
alongside the new body-PHI and own-header controls. All 20 pinned CI mutations
are caught, with zero survivors. Native ASan/UBSan runs of all three new and
seven edited C fixtures agree with their selected completing behaviors.
The auxiliary-query skip remains sound for the completed-base reason above.
Timings are guides on the shared machine. The implementation and
model hashes stayed fixed throughout the final verifier repeats.

Follow-up issues: none
