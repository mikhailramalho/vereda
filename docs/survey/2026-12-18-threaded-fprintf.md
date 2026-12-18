# Threaded fprintf and opaque output streams

The starting revision is `2bcc43869`. The discarded strerror change was
removed: both modified tracked files match HEAD, and its regression files and
survey were deleted. No message table or strlen unwind change remains.

The threaded walker already dispatched fprintf through threadPrint with format
index one. The bounded-buffer refusal was caused by the module-wide stream
use check: the same stdout handle was also passed to fflush, which was not an
admitted use. Rejecting that use rejected the earlier fprintf calls too.

The shared stream checker now admits fflush on intact standard streams. Its
summary permits zero or EOF, as the linked model does. Internally synchronized,
opaque FILE state remains unobserved by program memory accesses; output does
not introduce artificial data races on hidden libc implementation bytes.

Explicit output streams now use a common checker for fprintf, fwrite, fputs,
and fputc. In addition to intact stdout/stderr, it admits ordinary streams
created by the linked fopen/fopen64, fdopen, tmpfile/tmpfile64 and popen models.
A finite pointer-use traversal proves model provenance through phi/select
values and nonescaping local or internal-global pointer slots. Every definition
and use is checked. Raw FILE access, unknown callees, pointer arithmetic and
unrecognized escapes remain refused. Opened handles receive normal private
access checks or shared lifetime/admission checks. The model call-tree check
also recognizes the already implemented allocation and library-ownership
builtins, enabling these stream-opening models in threaded execution without
admitting mutable globals.

Memory streams are excluded because their output changes observable user
buffers. Reading or writing a FILE representation is excluded because the
hidden-state abstraction would then be invalid. An unsupported consumer still
refuses the program rather than obtaining fabricated stream contents. These
are admission rules, not task-specific assumptions.

Formatting reuses threadPrint unchanged. The format bytes are read and every
%s argument contributes guarded SC reads and race candidates through
threadVariableOutput, including precision and terminator handling. Dynamic
formats, %n and observed printf/fprintf return values retain the existing
refusals. vfprintf is not the same dispatch path: its va_list requires argument
extraction rather than the direct variadic operands used by threadPrint. It
remains refused.

All benchmark pairs use ILP32, incremental BMC and k-induction, four concurrent
processes, an 8 GiB address-space cap and 120 seconds each. Threaded execution
selects bounded SC exploration without induction.

| Task | Property | Before | After |
| --- | --- | --- | --- |
| pthread-complex/bounded_buffer | no-data-race | UNKNOWN: unmodelled threaded call fprintf | 120-second timeout during walking |
| pthread-complex/bounded_buffer | no-overflow | UNKNOWN: unmodelled threaded call fprintf | 120-second timeout during walking |
| pthread-complex/bounded_buffer | unreach-call | UNKNOWN: unmodelled threaded call fprintf | 120-second timeout during walking |
| pthread-complex/bounded_buffer | valid-memsafety | UNKNOWN: unmodelled threaded call fprintf | 120-second timeout during walking |

Before, every sequential-prefix diagnostic also named pthread_mutex_init.
That was only the fallback prefix, not the threaded refusal. The after runs
did not reach another refusal or emit a completed verdict before the deadline.
The prefix-only mutex initialization was left unchanged.

Nine new regression sources each run at both widths. They cover stdout and
stderr, racing %s reads and joined race-free twins, shared tmpfile output with
safe and racing strings, and refusals for dynamic formats, %n and observed
FILE bytes. All 18 entries pass their expectations. Existing threaded output
checks pass: all 702 Vereda tests matching thread, pthread, print, stdio or race.

All nine sources were compiled with native Clang ASan+UBSan at both widths.
The local toolchain lacks the i386 ASan archives, so 32-bit links could not
complete. The six defined 64-bit programs run successfully with leak detection
disabled; the three intentional C data-race cases are compiled
but not executed natively. ASan/UBSan cannot validate a no-data-race verdict.

Review fixes on top of `be8563501`: fflush now guards FILE access checks with
an argument-is-nonnull condition, admitting both nullable opened handles and
literal `fflush(NULL)` without weakening fprintf/fputs/fwrite/fputc checks.
The all-streams form retains the opaque-state admission checks, refusing
observable FILE bytes and memory-stream buffers. Threaded memtrack now queries
the same library-held flag as sequential memtrack: live library-held objects
are roots and are not lost candidates, so their reachable objects are tracked
too. This is independent of the allocation's function name; lost strdup
allocations remain leaks. Thirty regression runs (both widths) pass their
expected TRUE, FALSE_DEREF, FALSE_MEMTRACK or conservative UNKNOWN results.
All 993 Vereda tests matching thread, pthread, print, stdio, race, leak or memtrack pass.
Native ASan+UBSan runs pass with leak detection disabled; LSan was not run, and
i386 ASan libraries are unavailable.
The swap probe retains its deliberate data race and is not executed natively.

Follow-up issues: none
