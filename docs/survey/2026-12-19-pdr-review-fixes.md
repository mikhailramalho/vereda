# PDR certificate, scheduling and output review fixes

This change builds on the scalar PDR implementation in 35c5cda08. The
adversarial review found no wrong full-tool verdict, but the independent
certificate could miss a reachable error on a path bypassing an unreachable
loop. BMC happened to find that error first. The correction belongs in the
transition extraction, independently of the BMC scheduling order.

## Classifying checks by paths

Before header havoc, the walker still records initialization from the original
guarded arrivals. The arbitrary iteration now starts under a fresh Boolean
path marker, with the same empty prefix facts as before. After the complete
walk, every check is projected twice: substituting false for the marker gives
its bypass component, and substituting true gives its arbitrary-iteration
component. Prefix checks do not depend on the marker and remain in both.
An error after a CFG merge can have both components. Its visitation order
relative to header extraction is irrelevant.

The backedge guard and post-state expressions use the true projection. The
independent bypass-safety query uses the false projection, even if
initialization is unsatisfiable and the proposed invariant is false. No
additional reachability approximation or arithmetic abstraction is involved.
A standalone extraction/certificate regression exercises exactly this case;
the two review C reproducers also run through BMC and a native sanitizer
harness with input p = 50.

## Deterministic interleaving

The previous advance operation could block arbitrarily many obligations at a
single frontier before allowing the next BMC bound. The new operation is a
resumable state machine. It retains the obligation stack, generalization cube
and deletion index, propagation position, and frames between calls. Each work
unit performs at most one SMT query; the final independent certificate takes
at most four. An exhausted quota always returns progress, including in the
middle of literal dropping or predecessor search.

The driver supplies a finite quadratic quota at each BMC bound. This keeps
early BMC opportunities inexpensive and increases proof work at later bounds.
It also yields after completing one propagation round, even when quota
remains. The quota depends only on the bound; elapsed time never influences
search scheduling or a verdict. PDR still cannot answer FALSE, and every TRUE
still requires bypass safety, initiation, consecution, and error exclusion.
The exhaustive two-bit-map regression now yields after every individual query
and verifies that all 256 maps still agree with explicit reachability.

An initial one-times-bound-squared quota recovered all four reported FALSE
tasks but lost cal22 at the 120-second sample limit: too much work moved into
expensive higher-bound BMC checks before completing its proof. The final
quota is twice the square of the bound. The measurements below record the
final implementation, rather than mixing results from those two schedules.

## Properties and source witnesses

PDR success reports the retained BMC walk's property inventory, matching the
ordinary proof paths. The opposite-branches regression again uses PDR with
its original three-property expectation in both data models.

A checked final frame is exported as one conjunction of clauses at the loop
header. Its bit literals reuse the source predicate formatter's name, width,
projection and scope checks. Each stored cube is negated; all clauses must
translate exactly or the PDR path emits no correctness-witness file.
Comparisons yield Boolean integers, so bitwise conjunction/disjunction avoid
short-circuit CFG splits when importing the invariant for independent replay.
The witness regression exports a relational PDR proof, imports it with PDR
disabled, and proves it by ordinary induction. A source-less IR case verifies
that an unexportable proof does not create an empty invariant_set.

## Validation

The four reported FALSE tasks now finish through BMC within their 60-second
budgets: resistance.2.prop1-func-interl in 0.762 seconds, lann.1.prop1-func-interl
in 4.801, brp.4.prop1-func-interl in 34.968, and
leader_filters.6.prop1-func-interl in 46.274. Matched --no-pdr runs take 0.729,
2.302, 6.531 and 15.190 seconds. The revised schedule preserves all eight
previous PDR TRUE gains; cal22 takes 114.810 seconds and
resistance.1.prop3-back-serstep takes 87.156 seconds.

The completed 60-row sample gives 8 TRUE and 52 TIMEOUT, preserving every
previous proof with zero wrong verdicts against the YAML expectations. Both
complete ctest halves give 8,757 passed and 126 existing skips (124 FUTURE,
2 KNOWNBUG), with zero CORE skips or remaining failures. The two parallel-run
timeouts passed separately: sc_native in 217.39 seconds and source_invariants
in 33.63 seconds. Final focused and witness/native runs pass all 11 and all
4 checks respectively.

Per-task hardware and complete ctest measurements are recorded in REPORT.md.
The hardware population is the same original 60-row sample plus the four
specifically reported FALSE regressions. Each task uses its YAML property and
data model. Address-space limits, CPU affinity, three-verifier concurrency and
bounded ctest completion chunks follow the task instructions. Wall times are
shared-machine diagnostics. The full hardware population and external witness
validators are outside this run; witness replay is checked by the existing
induction importer.

Follow-up issues: none
