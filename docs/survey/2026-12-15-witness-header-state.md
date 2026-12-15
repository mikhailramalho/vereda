# Witness candidates at source loop entries

Issue #1725 follows #1099 and PR #1709. The merge includes #1840's do
insertion and memory-witness support. This change completes empty-for and macro
source insertion, preserves integer locals at loop entry, and reconstructs
widened header values. Review also exposed an overbroad division/remainder
rejection in the frontend; constant nonzero divisors must remain usable.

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
backedge, rather than in the latch condition. The marker uses #1840's always-true if immediately after the literal do keyword, outside the body's declaration scope. Macro do keywords use the same placement after preprocessing. An omitted for
condition becomes a marker followed by true. Lexical punctuation scanning
honors strings, character literals, comments, nested delimiters, and physical
line splices. The original translation unit is never rewritten for verification.

The marked copy is compiled without sanitizer flags. Its only purpose is to
supply a closed integer expression, whose initiation and preservation are
checked independently. Sanitizers, their operand checks, and all property
selection remain on the original program. Division and remainder require a nonzero integer constant divisor in the AST.
Signed division by minus one additionally requires a constant numerator that
cannot be the minimum signed value; the same rule applies to remainder. Calls and side effects retain their existing rejection.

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

The observer declaration has `memory(inaccessiblemem: readwrite) nounwind willreturn`,
so temporary calls preserve the observed function's ordinary-memory and return attributes.
After the optimization pipeline, every observation call is removed. Its SSA
operand becomes a debug value on a dedicated inert entry anchor (freezing the
constant false). The anchor distinguishes these captured entry bindings from
ordinary debug updates belonging to instructions executed inside the header.
Binding collection also reads records on the first ordinary instruction for
unobserved pointers, while captured integer bindings retain precedence.
Pointer phis and dominating pointer instructions remain admissible bindings.
Alloca leaves denote addresses both during header reconstruction and in the
subsequent private-expression binding phase. This
preserves the memory-witness support brought in by the merge.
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
removing the calls after optimization selects a legal execution of the observed
program rather than imposing a constraint on program state. A candidate is
a predicate of those observed values. Entry and backedge obligations establish
that predicate before it can support a safety proof; a refuted predicate is
discarded. Reconstructing a header expression from the arrival's own leaves is
necessary to use the same predicate at every obligation.

This is the smallest useful observation mechanism for source integer locals.
It deliberately does not try to infer a missing source value from a changed
integer width, or identify declarations by LLVM temporary numbering.

## Regression evidence

Five safe/failing pairs cover empty for, macro keyword, unsigned-char
widening, overwritten header locals, and sanitized candidate arithmetic. Each
pair runs at both target widths. “All-checks mode” refers only to the extra test
RUN lines in kinduction_marker_all with `--property all -DALL_CHECKS`.
The safe programs maintain a masked relation even
between iterations where a property is checked; the twins violate it before
the third checked bound. A false witness must be refuted, never trusted.
Frontend tests also exercise macro for/do keywords, variadic for-header macros,
whole-loop macros, promoted unsigned-char globals and their failing twin,
conditions that update a variable after the entry observation, an unbraced do with a
comment before its semicolon, nested semicolons in a for initializer's struct
definition, and constant-divisor validation before folding.

The older witness fixtures had stale physical line numbers, so several were
testing rejection instead of their named expression. Their locations now name
the actual loop. The nonlinear and global safe fixtures consequently pass and
are promoted from FUTURE. Invalid expressions and the deliberately non-loop
location remain negative tests. Frontend subprocesses use an isolated temporary
root, avoiding interference from stale-temporary cleanup in concurrent runs.

The sanitizer executions use a deterministic implementation of the nondeterministic
builtin and a trapping implementation of the assertion builtin. Native 64-bit
ASan+UBSan executions agree with every expectation. Fresh executions of all
25 distinct frontend-test programs also agree: 17 safe exits and eight deliberate
traps, with no sanitizer diagnostic.

A quadratic probe exposed the existing product abstraction: symbolic products
become uninterpreted functions without exact refinement and can refute an
otherwise inductive quadratic claim. This issue does not change that separate
abstraction. The regression sources instead use bitvector relations
that exercise the new binding mechanism without requiring product refinement.

The focused witness/marker suite completes 189 tests: 187 pass, one retains its
existing FUTURE skip, and one cannot execute its native 32-bit validation in
this environment. Both witness_input widths and all four do-witness runs pass.
The 24 marker configurations compared with the main executable preserve every
definite verdict and add four proofs: dead-header and widened locals at both
widths. All ten remaining marker sources, including the two extra all-checks
executions, agree with native 64-bit ASan+UBSan results.

An additional 82 width configurations cover C witness fixtures whose RUN lines
do not already request both widths. Of these, 76 meet their existing expectations
and two retain the nonlinear-without-witness FUTURE skip. Two 32-bit runs emit
the correct ILP32 metadata instead of the fixtures' LP64-only expectation.
The long-based INT64_MIN fixture correctly becomes safe with 32-bit long, and
Clang rejects the __int128 fixture for i386. These are width-specific fixture
limitations; they do not establish an incorrect verifier answer.

Individual before/after outcomes and remaining execution limitations are
recorded in REPORT.md. The duplicate do twins were removed in favor of #1840's safe and
failing fixtures; macro and unbraced do coverage remains in witness_input.py. Its relational
do safe/failing cases also retain the removed twins' distinct relation between
two changing locals.
The entry anchor and its binding precedence address the same do-loop binding
failure as PR #1867's first-record rule, so that PR is unnecessary for that fix
once this change lands. This conclusion concerns its binding fix, not unrelated
work that might later be added to that branch.

Follow-up issues: #1902.
