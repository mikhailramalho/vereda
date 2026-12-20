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

An activation's storage allowance is 16 times the configured term budget times
the largest observed span of instructions actually visited within its
iterations, with a minimum footprint of one. Header resumption starts a new
observation span. Only instructions on taken paths can supply allowance;
suspended or unvisited code cannot increase the recorded footprint. Unvisited switch arms and other unvisited callee blocks
supply no allowance. This replaces transitive static callee-size normalization,
which let a short path through a 3,000-case switch buy millions of iterations.
The storage snapshot survives ordinary suspension/resumption, but only gates
folded and small exact-count extensions. Explicit bounds retain their ordinary
meaning. A small exact count uses both resource meters, without a minimum
iteration charge. No elapsed-time test selects an allowance or verification
strategy.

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

The final 60-row repeat preserves all 42 TRUE answers, with 16 timeouts and
two out-of-memory UNKNOWN results; no definite YAML answer is wrong. Mono3_1
now returns FALSE in 11.54 seconds, and the default-budget 700,000-iteration
p36 error is found. The switch probes' isolated paired medians are 0.512 seconds
against main's 0.512 for 600 cases, and 1.387 against 1.586 for 3,000 cases,
with comparable peak memory. The ten-million-iteration mono-crafted_10 task
now completes TRUE, retaining more state than main's much shorter timed-out
prefix; ordinary search is deliberately not terminated by the extension meter.

Both CTest parity halves cover 8,889 unique configurations: 8,763 pass and
126 expected non-CORE cases skip, with zero CORE skips or unresolved failures.
All 20 pinned CI mutations are caught, including every previously surviving
mutation. A further retry fixture uses nondeterministic delay without changing
its completed sums, restoring its cooperative-base-retry assertion. Native
ASan/UBSan runs of all 25 edited/new C fixtures agree with their selected
completing behaviors. All 17 definite deep TRUE answers are preserved; the
slow proof returns TRUE in 74.77 seconds on its isolated rerun (main: 86.52).
The remaining deep task times out on both main and this change under load. The mock harness that timed out under load passes alone unchanged.

Follow-up issues: none
