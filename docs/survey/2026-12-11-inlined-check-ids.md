# Preserve source property identities through induction inlining (#1533)

## Cause

The expansion introduced by #1475 (`b7707b2dd`) preserves source debug
locations but clones LLVM instructions. `Walk::assertion` used the instruction
address, together with the check selector, as its `ClaimKey`. Consequently,
`claim` allocated separate slots for two copies, instead of ORing their
violations as it already does for repeated visits to one instruction.
`checks::number` then advanced its per-function, per-kind counter for each
slot. The source name fix in #1475 did not fix that identity difference.

This explains the two assertion properties in `interval_calls_contexts_false`.
Under multi-property checking the two copied loop cuts also consumed separate
numbers: the assertions were numbered 3 and 4 instead of the original 2.

## Change and proof obligations

Immediately before an eligible call is expanded, give the callee's untagged
instructions distinct metadata nodes named `vereda.check.origin`. LLVM cloning
preserves the nodes. Its identity does not
rely on debug information, line numbers or instruction text: two different
instructions on the same line remain different checks. Tagging occurs after the recursion, indirect-call and frame-boundary audits,
and only for a function selected for copying. Instructions already copied
from an inner callee keep their existing tags. Failed inlining removes the
newly attached tags; successful callees are tagged only once.
The node also records the original function name, preserving the callee name
when an IR input has no debug locations. Instruction and loop locations use
that name as their fallback.

Ordinary assertions use that identity and their existing check selector as the
claim key. Copies now accumulate one violation term, the disjunction of all
visited copies. A model violating any copy therefore violates the property;
UNSAT proves every represented copy. No successful copy can hide another
copy's violation. Both division-by-zero and function-pointer offset checks use stable static
selectors, rather than potentially cloned operands. Auditing every other
explicit `assertion` selector found static tags, fixed strings, and a global
read-only object. The global deliberately distinguishes writes to different
objects and is not cloned by inlining. Existing incremental continuation
extends the same term as later call sites are visited.

`assertionKey` builds the common origin-and-selector key. Both assertion
insertion and the leak check's lookup use it. A tagged exit revisited while
collecting deferred leak guards must reuse its slot; looking up the raw
instruction instead would select the next, nonexistent slot and write past
the check vector.

Loop cuts deliberately remain separate slots with separate `loopHeader`s.
The driver retires loops using their individual unwinding obligations, and
`innerCuts` identifies a particular header to refine. Merging those slots
would lose proof information. They instead retain the original header
terminator's identity for numbering. `checks::number` advances the counter
once per original cut. The result table groups equal public IDs, reports a
failure if any copy fails, and reports success only if every copy was checked
and holds. Unchecked groups count once too.

Candidates are not source program properties. `claimCandidate` remains keyed
by stable candidate ID and loop, with `baseCandidate` identifying internal
base obligations. `Candidates::checks` and `innerChecks` still hold the actual
slot indices used by `inductiveStep` to drop refuted candidates. The driver
requires every outstanding loop step, or a completed base proof; candidate
initiation and preservation remain independent for each copied header. The
change introduces no shared hypothesis between call sites.

Each trace event still stores its own violation guard and location, even when
its check slot is shared. Witness replay selects the event reached by the
model. Source reporting uses the callee's location, and the witness regression
checks the second invocation's limit and a target waypoint naming `loop`.

## Validation

The assertion twins run both data models, both ordinary and multi-property
output. Only the second call can fail in the false twin. Against main,
its two properties (one passed, one failed) become one
failed property, with the original `loop.assertion.1`. The safe twin changes
from two passed properties to one passed property. Verdicts stay FAILED and
SUCCESSFUL respectively. Runs without induction agree with the new IDs and
counts. The interval regression again expects only `loop.assertion.2`.

A separate reach-error regression disables loop summaries and requests a
violation witness under the unreach-call property on both data models. It
retains FAILED, one property, and a concrete second-call witness. The existing
inlined-names regression also passes. A debug-free IR regression has two
different assertion instructions with identical empty locations. They remain
two properties in the callee, while their call copies share those IDs.

The division regressions cover both ordinary sanitizer-generated C and IR
with a defined handler body. The latter lets the enclosing callee be inlined
while retaining the walker's sanitizer interception. Before the selector fix,
it produces two division properties: two failed in the false twin, two passed
in the safe twin. Afterwards each has exactly one source property. The C
twins run both data models. A separate IR regression exercises repeated
visits to an explicitly tagged exit while deferred leaks are collected.

All new C tests and the edited interval regression were compiled and executed
natively with Clang address and undefined-behavior sanitizers. Deterministic
builtin adapters select three loop iterations. False assertion/reach-error
programs exit 1; the false division program reports division by zero and exits
1; safe twins exit 0. No unexpected sanitizer diagnostic occurs.

After the review fixes, both complete Vereda CTest partitions report
`100% tests passed, 0 tests failed out of 2454`, with five existing skips
each (123.70 s and 123.41 s). The seven new focused regression runs also
pass. Earlier source-identity and witness regressions remain covered by
the full rerun.

## Large driver measurement

The task is `ldv-linux-3.4-simple/32_7_cpp_single_drivers-usb-image-microtek.cil.out.i`
(1,227,468 bytes), with its unreach-call property, the 64-bit model and
`--k-induction`. Both versions run under `gnutimeout -s KILL 120`. The before
binary is the initial #1533 implementation with module-wide tagging; the
after binary contains the selective tagging and review fixes. Peak RSS is
the maximum `wait4` resident-set measurement over the front-end/verifier
process tree; walk time is the verifier's reported base-walk time.

| Version | Peak RSS (KiB) | Walk time (s) | Wall time (s) | Verdict |
|---|---:|---:|---:|---|
| Module-wide tags | 145,112 | 1.103 | 2.122 | FAILED |
| Only copied callees tagged | 144,276 | 1.143 | 2.178 | FAILED |

This single comparison shows 836 KiB less peak RSS and 0.040 s more walk time;
it does not establish a timing improvement. The largest libfc task was tried
first, but its initial walk did not finish in 120 seconds, so it supplies no
completed-walk comparison and is excluded from this table.

Follow-up issues: none.
