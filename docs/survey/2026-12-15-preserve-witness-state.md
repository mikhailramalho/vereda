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
witness-only proposals. When the ordinary proof has no candidates, replay
can supply observed ranges and congruences. When it already has candidates,
replay is restricted to congruences and runs only if at least one proposal
is absent from the proof's step lists. Existing copies of a congruence stay
in that replay's support closure so it checks every hypothesis independently.
Ordinary range proposals cannot trigger extra step solving after success
merely because a property file enables witness output. Replay diagnostics
use a separate witness label, including preservation queries and refuted
proposals. Results retain separate evidence; they do not replace the proof's
hypotheses or change its verdict.

For copied header state, a residue proposal follows exact phi-to-phi
backedge copies to a finite closure. For example, x' = y, y' = z requires
residue claims about y and z to preserve one about x. The entire closure
is checked together, including entry and all backedges; cycles terminate
by value identity. This lets replay check copied counters together when
the ordinary proof lacks their congruences, even if it already has ranges. Both even and odd proposals remain
subject to refutation. Replay never imports unobserved terms or treats the
producer's arithmetic or the copy closure as a proof.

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
than expecting the global to have been optimized away. At both data models,
main declines that claim because x is unavailable at its original width;
this change imports it and preserves the same FAILED verdict.

Across 30 relevant source fixtures at both data models (60 task configurations), main and this change agree on every
verdict: 36 SUCCESSFUL and 24 FAILED. There are no lost answers. The sample
includes recurrences, globals, observed ranges and residues, shadowing,
for-loop scope, retired loops, carried invariants and the new pairs. The
safe scalar test has an empty witness on main and checked parity predicates
with this change. After the main merge, the conditional-store safe test
already exports parity on main too; it remains regression coverage for
preserving and naming promoted global state. Both false twins remain FAILED.
Prepared-IR inspection confirms that full scalar phis survive and that no
observation helper reaches the walker. Promoted globals retain their source
binding at the phi; the source-cell guard remains for nonpromotable cells.

The four new C fixtures are also checked with defined native implementations
of nondeterministic input and reach_error, compiled with ASan and UBSan.
The safe fixtures complete normally and the false twins reach the error
exit in the 64-bit checks, without sanitizer diagnostics.

Review identified two regressions caused by replaying proofs which already
had candidates: redundant refutation messages in
kinduction_independent_drop_abstract_safe, and extra step-solving messages
in kinduction_settled_step_safe. Their original negative expectations are
kept. The pointer-witness execution test now requires both expected pointer
predicates while permitting additional checked scalar predicates, such as
(other == 0LL). All emitted predicates still participate in its native
header checks.

All 20 focused regression configurations pass, covering both data models
of the two unchanged negative-expectation tests and the preserved-state
pairs. The existing guarded-witness execution test also keeps its requirement to admit every
reachable even counter tuple and reject an odd counter. A blanket ban on
replay for proofs with candidates loses that parity predicate after
full-width state retention, so missing congruences receive the narrower
replay above. The 60-task comparison still gives
36 SUCCESSFUL and 24 FAILED, identical to main. The 64-bit pointer-witness
execution checks agree with the verifier for both safe and false fixtures,
including ASan and UBSan checks of the exported predicates.
External witness-validator acceptance has not been checked.

## Remaining scope

This is the integer scalar version of preservation. It does not reconstruct
state erased by a compiler before Vereda receives the module. Nonpromotable
globals with a phi-fed store already at the header remain subject to the
existing source-cell availability guard; it must not name their old cell
value as the source state. Debug
fragments, aggregates, noninteger recurrence state, and stores through
aliases need a separate source-location and cell model. Existing scope
checks continue to decline predicates which cannot safely name a source
variable. Replay enrichment remains partial: proofs with candidates do not
try additional observed ranges, and congruence proposals remain bounded by
the existing producer and its copy closure.
Empty witnesses can therefore still be correct output when no source
predicate can be discharged.

Follow-up issues: #1917.
