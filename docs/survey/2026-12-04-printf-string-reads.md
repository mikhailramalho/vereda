# Validate string arguments read by formatted output

This change checks %s and %ls in constant narrow printf, fprintf and
dprintf formats, using the ordinary null, freed, expired-local and object
bounds properties. Precision zero reads nothing; a negative dynamic
precision is omitted. Other output functions retain their existing models.
LLVM's builtin substitutions are disabled on these string-format calls so
that replacing printf with puts cannot bypass the checks. Unknown formats
are preserved until promotion can expose a constant format.

Unknown provenance or a symbolic object size no longer throws Unsupported.
When no finite bound is available, the existing plain-read fallback checks
one character. This preserves verification progress, but does not establish
termination of an unresolved suffix. Issue #835 tracks that remaining gap.
The two pfscan KNOWNBUG records retain their previous FAILED verdicts.

For narrow strings, memory suggests possible NUL locations from known
bytes, array stores and the object's last byte. The search visits at most
32 array nodes and proposes at most 32 locations. Suggestions are not
facts: each location is read again from the current state. A proof requires
an in-bounds zero at or after the input pointer in the same object. This
proves termination without walking every byte. Tests cover an overwritten
zero and a choice between different objects, so neither stale stores nor
a different object's terminator can establish safety.

If that proof fails, the finite scan remains. Arbitrary large buffers
without a provable terminator can therefore still be expensive. The
64 KiB successful-fgets regression exercises the cheap proof directly.
These measurements do not establish constant cost for all string contents.

A module that calls setlocale may successfully convert a non-ASCII wide
character, or encounter an encoding error. The conversion result is
nondeterministic, keeping later %s checks reachable. Without setlocale,
the C-locale failure remains. This is a conservative abstraction rather
than a complete locale or multibyte-output model.

The read check simulates preceding %n stores on an entry-memory copy,
sharing their values with the ordinary post-call stores. The existing
actual %n handling is unchanged. Suppressing actual %n writes after an
encoding failure is a separate existing defect, tracked in #876.

## Scope and dependencies

The earlier scanf termination changes, puts/fputs/fputws interception,
fortified-output handling and post-call %n replay are removed. The
vereda-string-output attribute and duplicate Python integration test are
also removed. Direct user-defined output functions keep their bodies.

The imported cstd/scanf and scanf_malloc_2 tests ignore scanf's result.
EOF can leave their buffers uninitialized, so their corrected expectation
is FAILED and they are CORE. The importer preserves this correction.
The C bodies are unchanged; #837 records the upstream expectation issue.

Successful bounded scanf string conversions still need a separate model
fix (#881). Deferring that work means this change can expose false alarms
when a subsequent printf relies on scanf's missing terminator guarantee.
No scanf fix or benchmark benefit from it is included here.

## Validation

Validation uses LLVM 23.1.6, camada 0.27 and RelWithDebInfo builds on the
shared machine, restricted to CPUs 20-39 and 60-79. Timing screens here
are regression diagnostics, not final speed claims from the benchmark box.
Final suite and paired-screen results are recorded below after completion.

The competition source revision is f3feef51a07ffe7c6ef58f3da3b7fe041af4fd25.
Actions run 46948623690 selects svcomp27-freeze, whose annotated tag object
is 512ee1818822b96cec1b27341112a9d3b46c8d5a. The benchmark sources are taken
from the tag's commit, rather than treating the tag object as a commit.

An initial 72-task Juliet memsafety screen changed three safe-labelled
CWE690 tasks from TRUE to FALSE. Their ldv_strcpy wrapper omits the NUL.
All three sources are byte-identical at the competition revision and
upstream 033f2a20c9384f79225e98d060a7b3719d5a66e7. This is the same benchmark
wrapper defect tracked in #834, not evidence that the metadata is correct.
The tasks are char_malloc_02_good, char_malloc_68_good and
char_realloc_67_good under CWE690_NULL_Deref_From_Return.

Follow-up issues: #263, #632, #833, #834, #835, #837, #876, #881.
