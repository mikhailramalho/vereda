# Witness declaration identity across linked C units

Issue #1727 follows #1173 and PR #1702. The frontend deliberately collected
Clang declaration evidence only for a single input. Its records contained just
function and object names. Removing the single-input restriction alone would
let a same-named internal declaration in another translation unit supply the
wrong binding. The renderer also rejected all duplicate global source names,
even when they denoted distinct internal objects in distinct units.

The reproduction links three units. One defines the external unsigned `s`;
another declares it and updates it through a pointer alias inside `count`.
The third has its own internal `s`, initialized to seven, and another internal
`count`. Main proves the safe program but emits no loop predicates. The failing
twin changes the update through the alias and reaches `reach_error` in the base
case.

## Declaration evidence and source locations

Collect the AST of each C unit with its actual compilation arguments before
linking. JSON records retain the original compilation-unit path, source
function and object names, their linkage, and the declared canonical integer
type. Earlier static declarations continue to establish internal linkage for
later extern declarations and function definitions with no storage class.
Keep the existing exclusions for macro names, renamed declarations, local
conflicts and declarations appearing after the function definition.

Match the function's debug compilation unit and original source name, rather
than the LLVM symbol that the linker can rename. An internal object must belong
to that exact debug compilation-unit node. Equal paths alone do not establish
internal object identity: the same source can be compiled twice. An external
object instead requires its linked symbol to equal the declared source name.
Require the recorded linkage and canonical integer type to match as well.
The ordinary debug type, width, signedness, qualification and lexical checks
still apply. Proven declaration identity replaces the module-wide duplicate
name rejection; distinct internal objects from other units cannot hide the
binding established by Clang in this unit. Missing or malformed evidence keeps
the conservative fallback, now requiring a file-scope definition to belong to
the function's own compilation unit.

Linking also exposed `count.5` in the witness's function field. Correctness
annotations now use the debug subprogram's source name. Their source filename
and location distinguish the two C functions named `count`. Intermediate
module filenames include the input index so equal source basenames cannot
overwrite one another before linking.

This changes only the translation of checked candidates into source predicates.
It adds no induction hypothesis, removes no program check and changes no solver
verdict rule.

## Aliasing and independent checks

A pointer alias does not introduce another source value for a scalar global.
The linked fixture deliberately writes through the alias and checks through
the original name. Both names access the same modeled cell; the exported
predicate uses the independently established source binding for that cell.

A preheader snapshot can use a global name only while that cell retains the
snapshot's value on every path to the annotation. Extend the renderer tests
across signed and unsigned 8-, 16-, 32- and 64-bit cells: direct stores and
stores through LLVM global aliases independently occur on the entry path or
backedge. Each writer must prevent the snapshot from being named as today's
global. No-write cases still render. The existing conservative memory-write
walk remains unchanged; an alias also prevents its private-read-only shortcut.

The new integration check compiles each emitted predicate at its actual loop
header in its original unit, including the entry, backedges and final condition
visit. It executes these instrumented sources with ASan and UBSan, in addition
to executing both unmodified verdict twins. A separate linked run uses equal
source basenames. Renderer tests reject wrong CU paths, linkage, types and
malformed evidence, distinguish internal objects even with equal CU paths,
and accept the corresponding external binding across distinct units.

## Validation

The supplied configure and final build succeeded. All five linked regression
entries and the renderer test passed. Twenty explicitly recorded tasks at both
data models gave forty comparisons with main: both binaries returned twenty-six
SUCCESSFUL and fourteen FAILED, with no UNKNOWN, wrong answer or lost answer.
The sample covers global, snapshot, shadowing, for-scope, carried, residue and
retired witnesses plus the linked twins; its filenames are in REPORT.md.

Both prescribed ctest halves reached the fixed outer limit without reported
failures. Continuations and isolated retries reconciled the complete 6,505-entry
manifest: 6,280 passed, 223 skipped and 2 unfinished. The two existing
summary_count_accumulator entries also produced no verdict under the required
limit when retried individually. These results remain unverified, rather than
being counted as passing. No timing claims or benchmark sweeps are made.

The bundled Clang lacks the 32-bit ASan runtime, so sanitizer checks use the
installed system Clang. Native 32-bit execution is blocked by the sandbox's
syscall policy (SIGSYS); the same ASan+UBSan binaries execute with qemu-i386.
Native 64-bit execution remains available. The CI check attempts native
execution first and uses the established emulator fallback only for SIGSYS.

Follow-up issues: source spellings available only through global alias declarations need their own declaration-to-cell evidence; native 32-bit sanitizer execution needs validation outside this sandbox; the two existing accumulator ctest verdicts need confirmation beyond the imposed cutoff.
