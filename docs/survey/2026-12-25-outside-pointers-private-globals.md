# Pointers from outside and globals whose address stays inside

A pointer read from an extern variable, returned by a bodyless function or read
from memory such a function wrote is an address decoded over every exposed
object. "Exposed" says only that the program captures the address somewhere, so
such a pointer could point into a static object whose address the program never
gave away. A later bodyless call given the pointer then overwrote the object: a
wrong FAILED.

## Rule

A defined static global is kept inside when two things hold. No code outside
the program can name it: `ir` marks the globals not reached from a definition
or alias without local linkage, a named section or a used list. It does so
before it drops what the entry never calls, as another file may call it. And
the whole-program pointer analysis says that the address does not escape. That
counts, on any path and in any iteration: an argument of a bodyless call, a
library model or an asm; a store in a variable outside code can name, or
through a pointer of unknown target; a conversion to an integer or an integer
read of the pointer's bytes; a variadic argument; the result of a function
outside code may call; and what can be reached from any of these. For this
question alone the analysis also starts from every global outside code can
name and counts what `printf` prints. Its other users ask only what the
program's own calls let out, and keep their answers and cost. For each address
that comes from outside, the encoding says that it lies in no such global, one
past included.

Everything else stays as it was: heap and stack objects (another object can
take their address later), thread-local globals, the library models' globals,
observed globals (one past another object may be their start), all objects
under the inductive step, and pointers read after `__VERIFIER_nondet_memory`.
The rule is off for a program in which an asm names a global in its text; a
call that only reads memory, not one of the C library's, takes a pointer and
returns a number; or `ir` makes a local of a public global that the entry
stores something other than a constant in, which removes the store another
file could see. The analysis counts none of these.

## Not adopted

Recording during the walk which addresses have got out so far would be more
precise, but a word read before an address gets out keeps its bits after, so
the constraint would have to wait for the end of the walk and be undone at the
next bound. It would also need every library model that drops a buffer
(`write`) to report it, and integer loads to look up provenance.

The analysis still counts `slotvec0` of the goblint-coreutils programs as
escaped. One `(void (*)(int))1` (`SIG_IGN`) makes every stored pointer escape;
without that, the blocks of all `xmalloc` calls are one object, which escapes.

## Measured

Main against this change, unreach-call, 60 s of CPU time a task:

| tasks | verdicts changed | CPU time, main | CPU time, this change |
| --- | --- | --- | --- |
| 2 goblint-coreutils nohup, 20 ldv-linux, 1 coreutils (memory safety) | 0 | 303 s | 303 s |

`instrumented_interval_nohup_comb` still gives the wrong FAILED after 45 s, and
`instrumented_nohup_comb` runs out of time on both: `slotvec0` is not kept
inside, for the reasons above. The small programs reduced from them are right.

Follow-up issues: none
