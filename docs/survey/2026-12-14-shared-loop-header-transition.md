# Shared loop header states for transitions (#1813)

This reuses the safety step from #1798 for the ranking work in #1796 and
candidate screening, as part of #1782.

The arbitrary transition used by ranking synthesis and candidate screening
previously selected a different pre-state policy from the safety step. Its
per-effect rules rejected pointer-bearing objects and several callee,
allocation, lifetime and initialisation effects. Even accepted pointer
PHI/select unions forgot offsets and admitted unreachable addresses.

The safety step, ordinary transitions and abstract inner transitions now
all call one header-state builder. It computes `analysis::headerWrites`
before mutating memory and passes the complete union to `havocHeader`.
Written bytes receive arbitrary bits, provenance and initialisation flags.
Unwritten objects and certified disjoint heap ranges retain their entry
values. Speculative pointer slots are checked against every destination,
including partial byte overlaps, before their values can limit writes.
Unknown writes conservatively forget all possible destinations.

Header pointer PHIs reuse the safety step's finite complete-pointer choices.
A PHI/select permutation of invariant roots retains each root's offset and
provenance. A shifted recurrence forgets its offset. An unexplained source
uses arbitrary header provenance rather than dropping that source. Pointer
aggregates and unsupported address spaces still decline the transition.
Neither memory safety nor a successful dereference is assumed to establish
a ranking premise. Ranking's existing body audit and exact certificate
checks remain in force.

The bounded termination remainder remains a separate proof. It can use a
finite SCEV iteration number to preserve unreached prefixes, or certify an
acyclic null-terminated link closure. These additional certificates are not
premises of an arbitrary transition. Its existing implementation is retained
under a separate name, and only the bounded remainder calls it. Replacing
that certificate with unconditional header havoc would discard useful
established answers; extending it is outside the transition change.

## Controls and proof gains

A new terminating control initialises two array elements to 1 and 2, then
uses a bounded inner loop to choose either complete pointer. Subtracting the
selected value decreases the outer unsigned counter without wrap. The old
inner transition allowed arbitrary offsets and could not prove this rank.
The shared transition proves it at both data models. Replacing 2 by 0 gives
a repeating execution. Its result remains UNKNOWN, never a termination
proof. A safety pair checks the selected value; replacing 2 by 3 produces
FAILED at both widths. The safe case is proved by induction using the inner
transition.

Solver unit checks also require arbitrary provenance for a pointer-bearing
written object, exact finite pointer choices, and initialisation flags that
can change on written bytes. A heap fixture combines a stable pointer slot,
a disjoint byte write and an indirect target. Its untouched neighbouring
integer and slot survive, while the indirect destination remains arbitrary.
Moving the byte write onto the last byte of the slot invalidates the union's
preservation plan. Validity queries require an explicit UNSAT result.

The comparison sample contains 30 source tasks at both data models, covering
ranking, nested transitions, heap slots, callee writes and candidate facts.
The existing pairs are `ranking_synth_pointer`, `ranking_loops_outer`,
`ranking_loops_inner`, `ranking_loops_sequential`, `ranking_synth_heap`,
`ranking_synth_interior`, `kinduction_havoc_heap_callee`,
`kinduction_havoc_heap_slot`, `kinduction_havoc_heap_carry`,
`kinduction_choice_range`, `step_candidate_path_facts`,
`step_candidate_foreign_facts` and `kinduction_heap_field`. Each uses its safe
and false source. The four new header-transition controls complete the sample.
Of 60 configurations, 26 retain SUCCESSFUL, 16 retain FAILED and 16 retain
UNKNOWN. Two UNKNOWN results become SUCCESSFUL. Ranking proof messages rise
from 12 to 14. There are no lost answers or verdict contradictions in this
sample. No timings were evaluated.

All four new C sources compile with AddressSanitizer and UndefinedBehaviorSanitizer
at both widths. With the deterministic choice selecting the second element,
both safe 64-bit controls exit normally, the assertion twin reaches the error
stub and aborts, and the repeating twin reaches the native observation limit
without sanitizer diagnostics. Leak detection is disabled because the sandbox
cannot run LeakSanitizer; address and undefined-behaviour instrumentation stay
active. Every native 32-bit executable is stopped by sandbox SIGSYS before
its test executes. Native 32-bit agreement therefore remains unverified.

The clean regression halves completed 6,506 configurations: 6,283 passed,
223 skipped and none failed. All eight new C configurations and the transition
unit passed. In each half the prescribed suite cap fired with one unchanged
accumulator FUTURE configuration unfinished. CTest therefore emitted no final
aggregate summary; this is not a full-suite pass.

Follow-up issues: Integrate the bounded remainder's SCEV-prefix and acyclic-link certificates with shared header havoc; repeat native 32-bit sanitizer execution in an environment permitting 32-bit system calls; complete the existing accumulator FUTURE checks beyond the local suite caps.
