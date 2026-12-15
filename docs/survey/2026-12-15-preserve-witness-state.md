# Preserve source loop state for correctness witnesses (#1828, part of #1176)

The empty local parity witness in the earlier erased-state study is
reproducible on main. InstCombine proves the assertion constant and drops
its recurrence because debug records do not count as uses. A scalar global
can instead survive as a recurrence after promotion while losing the debug
assignment at its header. An invariant generator cannot recover either
source state from the optimized property alone.

## Retain state through optimization

For k-induction correctness-witness requests, after promotion and SROA and
before the first InstCombine, preparation creates temporary observations:

* A complete, single-value debug record naming an integer loop-header phi
  causes an observation of that phi at the header. Its full bit width is
  demanded, including bits which the safety check does not use.
* A simple store directly to a debug-named integer global is followed by
  an observation of that cell. This prevents deleting or moving its state
  past the observation. Conditional stores are covered independently.

Each observation calls a fresh declaration; input names cannot impersonate
it. Tracking handles allow pruning to delete an unused declaration safely. Scalar observations affect only inaccessible memory. Cell observations
read their argument memory, retain no pointer, and affect inaccessible
memory. Both return normally and cannot unwind. They assert nothing about
their arguments. After models are linked and every real global use can be audited,
preparation temporarily removes the observations to allow entry-global
promotion. In witness mode the promoted alloca also gets a debug declaration,
so mem2reg can name the generated header phi, including when incoming stores
were sunk to the header. Existing assignment records keep their source
locations. Observations are then rebuilt, covering these new phis. Only
promotion and loop shaping run in this gap, with no combining pass.
Preparation removes all remaining calls and declarations after the last
combining pass, before the walker and candidate discovery run.
There is no extra source memory, nondeterminism, check or assumption in the
verified graph. The observations restrict optimization of the source graph;
they do not supply evidence for an invariant. Other verification modes keep
their existing pipeline.

Keeping the phi is necessary but insufficient: LLVM can still fold the
parity property itself. A range inferred from the first two visits is not
an evenness proof. The witness-only replay now also takes congruence
proposals from the existing recurrence producer, limited to the current
header and values present in the retained header observations. It checks
these in the same fresh initiation and preservation replay as other
witness-only proposals. This replay runs even when the ordinary proof
already has candidates: a checked full-width interval can lose a formerly
exported low-bit predicate without losing the safety verdict. Replay
results retain separate evidence and supplement the ordinary proof's
exports. They do not replace its hypotheses or change its verdict.

For copied header state, a residue proposal follows exact phi-to-phi
backedge copies to a finite closure. For example, x' = y, y' = z requires
residue claims about y and z to preserve one about x. The entire closure
is checked together, including entry and all backedges; cycles terminate
by value identity. This restores the existing four-counter projection
regression after retaining its full-width state. Both even and odd proposals
are still subject to refutation. Replay never imports unobserved terms or
treats the producer's arithmetic or the copy closure as a proof.

The ordinary success proof, feasible base-header requirement, source scope
and type checks, and checks over all invocation paths still apply. This
also matters for non-power-of-two remainders: wraparound can invalidate a
proposed congruence, and the existing preservation obligation must refute
it. No checks were weakened or replaced by observations or time limits.

## Regressions and comparison

Two new safe/FAILED pairs cover a local unsigned recurrence and conditional
stores to an unsigned global. They start at 4294967294 and cross unsigned
wraparound. Safe updates add two (or four); the twin permits adding one.
Both data models use the unreach-call property and defined verifier
builtins. Safe tests require an emitted parity predicate; FAILED twins
reject correctness-invariant output. The old local parity regression now
requires a nonempty witness instead of documenting the missing invariant.
The witness-input regression now requires successful import of an identity-
updated global, followed by FAILED for its false relational claim, rather
than expecting the global to have been optimized away.

The focused nine-test run passes. Across 30 relevant source fixtures at both
data models (60 task configurations), main and this change agree on every
verdict: 36 SUCCESSFUL and 24 FAILED. There are no lost answers. The sample
includes recurrences, globals, observed ranges and residues, shadowing,
for-loop scope, retired loops, carried invariants and the new pairs. The
new safe scalar and conditional-store tests have empty witnesses on main
and checked parity predicates with this change; their twins remain FAILED.
Prepared-IR inspection confirms that full scalar phis survive and that no
observation helper reaches the walker. Promoted globals retain their source
binding at the phi; the source-cell guard remains for nonpromotable cells.

Clang 21 compiled all four new C files with ASan and UBSan for both data
models, using a defined native implementation of nondeterministic input
and reach_error. All 64-bit runs agree (normal completion for safe tests,
error exit for the twins), with no sanitizer diagnostics. The host rejects
native 32-bit execution with SIGSYS. The identical sanitized 32-bit binaries
agree under qemu-i386, with no sanitizer diagnostics. Native 32-bit execution
therefore remains unverified on this host.

The requested ctest halves reached their outer 295-second cutoffs before
completion. Their partial outcomes and subsequent repairs are recorded in
REPORT.md. The complete witness-related subset reports 149 passed, three
existing skips, and no failures across 152 entries.
This work does not measure performance or claim external witness-validator
acceptance. External witness validation was not run; network access was prohibited.

## Remaining scope

This is the integer scalar version of preservation. It does not reconstruct
state erased by a compiler before Vereda receives the module. Nonpromotable
globals with a phi-fed store already at the header remain subject to the
existing source-cell availability guard; it must not name their old cell
value as the source state. Debug
fragments, aggregates, noninteger recurrence state, and stores through
aliases need a separate source-location and cell model. Existing scope
checks continue to decline predicates which cannot safely name a source
variable. Empty witnesses can therefore still be correct output when no
source predicate can be discharged.

Follow-up issues: extend preservation to nonpromotable cells with header stores and to aliased and aggregate source cells; preserve noninteger source state; validate the new witnesses with an external validator; run sanitized 32-bit tests on a host permitting native i386 execution.
