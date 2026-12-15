# Witness candidates at source loop entries

Issue #1725 follows #1099 and PR #1709. The supplied main executable and the
original frontend reproduce six independent rejection paths: unsupported do
and empty-for source ranges, macro keyword spelling locations, debug bindings
lost to widening, source locals dead at the header, and sanitizer control flow
in a marked copy. Remainder expressions also bypassed the frontend's division
rejection despite having the same zero-divisor and signed-overflow hazards.

## Source insertion

The AST selects a loop and its enclosing function. Keyword matching uses the
expansion location, so a macro spelling a loop keyword is located at its call
site. For a macro supplying the header or whole loop, Clang preprocesses a
private copy with claim-boundary tokens at that invocation. The claim is
expanded there, removed from the boundary, and type-checked only after insertion
at the expanded loop entry. This preserves macros in the expression and names
introduced by a for initializer. Linemarkers restore the invocation's exact
source line and column at the expanded loop keyword, including expansions with
statements before the keyword. An ambiguous expansion is rejected. A do claim is placed at body entry, before the first iteration and every
backedge, rather than in the latch condition. Compound bodies receive a marker
after their opening brace; unbraced statements receive a compound wrapper that
includes their terminating semicolon and intervening comments. An omitted for
condition becomes a marker followed by true. Lexical punctuation scanning
honors strings, character literals, comments, nested delimiters, and physical
line splices. The original translation unit is never rewritten for verification.

The marked copy is compiled without sanitizer flags. Its only purpose is to
supply a closed integer expression, whose initiation and preservation are
checked independently. Sanitizers, their operand checks, and all property
selection remain on the original program. Both division and remainder are
rejected in the AST before constant folding, including apparently harmless
constant remainders. Calls and side effects retain their existing rejection.

## Exact observations of source state

Debug records alone cannot recover a source value that ordinary optimization
has removed. In witness-input mode, after the existing safety instrumentation
and before mem2reg, the loader observes promotable integer locals at loop
entries. Only dominating declarations are considered. Each observation loads
the source slot and passes its value to a temporary opaque call. The call is
an optimization barrier for that value, not an assertion or an assumption.
Mem2reg consequently creates an entry phi even for a local overwritten before
its next ordinary read. Entry-only globals are localized later in the loader;
a second observation phase covers those new slots before their promotion too. The barrier preserves exactly that source value;
it does not extrapolate an initializer across a loop.

After the optimization pipeline, every observation call is removed. Its SSA
operand becomes a debug value on a dedicated inert entry anchor (freezing the
constant false). The anchor distinguishes these captured entry bindings from
ordinary debug updates belonging to instructions executed inside the header.
The program retains no observation load from memory: only promotable slots
were observed. No new safety checks are inserted and no existing check is
removed by the observation mechanism. The option is enabled only for an input
with compiled invariant markers.

InstCombine can still represent an observed unsigned char as truncation of an
i32 phi. The importer therefore accepts a closed, pure integer header DAG for
a captured binding, with leaves restricted to header phis and dominating
integer values. Unsupported memory reads, divisions, remainders, noninteger
operands, and side-effecting instructions do not enter that reconstruction.
The walker snapshots the arrival's phi values, temporarily binds the leaves,
and evaluates the reconstruction before evaluating the private candidate DAG.
It then restores all encoder bindings. It never uses a value cached by an
unrelated path or a preceding visit to the same LLVM instruction. The existing
initiation, preservation, and candidate-refutation obligations are unchanged.

The observation call can be implemented as a no-op accepting its scalar
argument. Optimizations must preserve that permitted implementation too, so
removing the calls after optimization selects a legal execution of the ghost
extension rather than imposing a constraint on program state. A candidate is
a predicate of those observed values. Entry and backedge obligations establish
that predicate before it can support a safety proof; a refuted predicate is
discarded. Reconstructing a header expression from the arrival's own leaves is
necessary to use the same predicate at every obligation.

This is the smallest useful observation mechanism for source integer locals.
It deliberately does not try to infer a missing source value from a changed
integer width, or identify declarations by LLVM temporary numbering.

## Regression evidence

Six safe/failing pairs cover do, empty for, macro keyword, unsigned-char
widening, overwritten header locals, and sanitized candidate arithmetic. Each
pair runs at both target widths. The all-checks pair additionally runs with
all properties enabled. The safe programs maintain a masked relation even
between iterations where a property is checked; the twins violate it before
the third checked bound. A false witness must be refuted, never trusted.
Frontend tests also exercise macro for/do keywords, variadic for-header macros,
whole-loop macros, promoted unsigned-char globals and their failing twin,
conditions that update a variable after the entry observation, an unbraced do with a
comment before its semicolon, nested semicolons in a for initializer's struct
definition, and remainder rejection before folding.

The older witness fixtures had stale physical line numbers, so several were
testing rejection instead of their named expression. Their locations now name
the actual loop. The nonlinear and global safe fixtures consequently pass and
are promoted from FUTURE. Invalid expressions and the deliberately non-loop
location remain negative tests. Frontend subprocesses use an isolated temporary
root, avoiding interference from stale-temporary cleanup in concurrent runs.

The sanitizer executions use a deterministic implementation of the nondeterministic
builtin and a trapping implementation of the assertion builtin. Native 64-bit
ASan+UBSan executions agree with every expectation. Native 32-bit executions
are blocked by the execution sandbox's i386 syscall restriction (SIGSYS);
the same 32-bit sanitizer binaries agree under qemu-i386. This is supplemental
execution evidence, not a claim of native 32-bit validation.

A quadratic probe exposed the existing product abstraction: symbolic products
become uninterpreted functions without exact refinement and can refute an
otherwise inductive quadratic claim. This issue does not change that separate
abstraction. The regression sources instead use bitvector relations
that exercise the new binding mechanism without requiring product refinement.

The final focused suite has 51 tests: zero failures and one existing FUTURE
skip without a supplied witness. Comparing 56 configurations with the supplied
main executable, using the same frontend for both, preserves every definite
answer and adds six SUCCESSFUL answers: dead-header locals, widened locals,
and promoted bytes, each at both target widths. The original frontend and main
return UNKNOWN on all twelve safe shape/width reproductions. No wrong verdict
was observed. Four prepared local/promoted byte modules also pass LLVM's IR
verifier at both widths.

The prescribed 295-second odd/even full-label runs hit their outer limits, so
their unfinished tests were resumed in bounded batches. Interrupted cases were
retried individually, allowing the existing regression timeout to finish.
All 6528 tests have a completed result: half one has 3151 passed and 113 skipped;
half two has 3154 passed and 110 skipped. There are no reported failures.
The two accumulator RUNs are skipped after their 300-second regression timeout;
they did not yield a verified verdict. Other skips retain their existing test
modes. The first initial half precedes the final promoted-global and entry-anchor
adjustment; affected witness cases are rerun in the final focused suite.
Native i386 execution and the skipped cases remain validation limitations,
rather than weakened checks.

Follow-up issues: Extend observations to memory cells; refine symbolic products for nonlinear candidate preservation; execute the 32-bit sanitizer twins natively on a host permitting the i386 syscall ABI; rerun the timed-out accumulator cases on the benchmark host.
