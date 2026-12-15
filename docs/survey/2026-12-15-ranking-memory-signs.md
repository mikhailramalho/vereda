# Inductive signs for isolated memory cells (#1715)

The SSA sign proof from #1056 / PR #1708 deliberately made every load
unrestricted. A global used in a helper, or a local singleton array that
remains in memory, therefore lost positivity when its loop stored and
reloaded its step. The global and local regressions both returned UNKNOWN
at 32 and 64 bits with main's binary. Ordinary scalar globals
used only by main can already be promoted to SSA; they do not reproduce
the remaining memory gap.

## Joint memory and SSA induction

Extend the finite sign domain with audited memory cells. Each admitted
object contains exactly one full-width integer cell. Walk every use of
its address, allowing only simple, identically typed full-width loads
and stores in the analyzed function, and constant zero-offset GEPs.
Reject address escapes, pointer conversions, partial or overlapping
accesses, atomics, volatile accesses, and accesses in other functions.
This is a syntactic ownership proof; it does not assume that an alias
analysis finding no known writer proves the absence of writers. In addition,
inspect every module write: any store not proved within the bounds of a
fixed global or static allocation declines memory invariants. An opaque
pointer can designate a cell without occurring in its address-use graph;
the new opaque-store regression specifically covers that distinction.
Defined calls are covered by scanning their bodies, including pointer
writes outside the target loop. No callee memory-effect attributes are
used as a substitute for this audit.

A global contributes its integer initializer. All of its stores must be
in the analyzed function. Reject thread-local and externally initialized
globals. Reject memory invariants when the module contains an opaque
call or assembly. Defined callees writing the global are detected by the
complete use audit, including writes that occur outside the target loop.

A static local allocation contributes the union of its stores, with no
uninitialized seed only when every load is dominated by a full-width
store. Its allocation must have exactly the cell's storage size. Lifetime
starts must be in the function entry block and dominate every store.
The generated uninitialized marker is a modeled byte-preserving no-op;
lifetime markers do not store integer values. A memory pre-state fact
additionally requires the allocation and an initializing store to dominate
the target header. This excludes facts about a local initialized only
inside the target iteration.

Compute memory and SSA signs together, starting with empty instruction
sets and the admitted initial memory seeds. Each cell takes the union of
all its stored values, using the existing audited branch refinement at
the store. Every tracked load takes its cell's set. A changed cell wakes
all its loads; changed SSA definitions wake their users. A store derived
from unaudited instructions contributes every sign. Every set only grows
and has three bits, so closure terminates without a heuristic, widening,
iteration limit, or time-dependent switch. Existing modular ConstantRange
transfers retain the source bit widths and do not use nowrap promises.

Induction over concrete execution events establishes simultaneous
soundness: initialization supplies the first value, each executed store
puts a value admitted by the closed SSA transfer into its cell, and each
load reads an admitted initializer or store. Local initialization dominance
supplies the base case before any observed read. Taking all stores across
the entire function covers backedges, enclosing loops, and repeated calls;
the proof never substitutes the first iteration for later entries.

Conjoin the proved cell signs on ordinary byte-memory reads from the
ranking transition's pre-state. Also propagate them to SSA phis and
external scalar bindings through the existing sign analysis. The actual
transition still executes every store, load, branch and supported call.
The strict-descent query and body/call audits remain unchanged. A store
of zero adds zero to the invariant; an untracked writer leaves the old
arbitrary-memory proof in force. No memory-validity failure is used to
remove a continuing transition.

## Validation

The new safe and FAILED twins each run at both widths. They cover a
global in a repeatedly called helper, a local singleton array, and a
value selected by a positivity guard before storage. Separate FAILED
cases cover a callee writing a global, an address passed to a writing
callee, and a partial byte store. An opaque pointer store before the loop retains
UNKNOWN rather than assuming that the unescaped cell is unchanged. All
20 verifier configurations produce the expected verdicts. Four of the six safe configurations improve from
UNKNOWN to SUCCESSFUL; the guarded stores already succeeded on main.

A fixed sample of 60 relevant configurations compared main
binary with the changed binary: 24 retained SUCCESSFUL, 18 retained
FAILED, 14 retained UNKNOWN, and four gained SUCCESSFUL. There were no
lost answers or contradictory definite verdicts. No timing comparison
was performed.

All ten new C configurations compiled with clang ASan+UBSan for both
widths. Native 64-bit safe runs returned zero without sanitizer diagnostics,
and the zero-step witnesses kept running until stopped.

The existing flag-state lasso fixture initially bypassed its required
repeated-state diagnostic because the new proof established that its gate
stays zero. Square that gate in its callee as well, preserving the concrete
behavior while requiring the callee-write refusal. Both widths then retain
the original repeated-state expectations, and the unchanged fixture is kept
as termination_lasso_flag_ranking.ll, which expects the new ranking proof.

`ctest -L vereda` passes.

Follow-up issues: #1856, #1857, #1858.
