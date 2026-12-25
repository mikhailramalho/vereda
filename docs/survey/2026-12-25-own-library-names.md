# A program's own function with a library name

A program that defines `int abs(int x) { c = c + 1; return c; }` and loops
`while (c < 3) abs(1);` got FALSE_TERMINATION. Two steps took the call for the
library's before the walk began. Clang folds a call to a name it knows and
marks the definition itself free of side effects; LLVM's passes then fold what
is left by name (`atoi`). The walker already runs the program's body, except
for `setjmp` and `longjmp`, which the lowering of jumps took by name.

C reserves these names (C17 7.1.3), so the behaviour is undefined, and
compilers do not agree on it. With each function returning a value the
library's would not, and counting its calls:

| Function | clang -O0 | gcc -O0 | either with -fno-builtin |
| --- | --- | --- | --- |
| malloc, calloc, free, atoi, printf, rand, strdup | own body | own body | own body |
| isdigit, floor, ffs, strcpy, realloc | own body | library's | own body |
| memset, memcpy (constant size) | library's | own body | own body |
| abs, labs, fabs, strcmp, strchr, memcmp, strlen of a literal | library's | library's | own body |

So compiled by either compiler without `-fno-builtin`, the loop above does not
end.

## The rule: follow the source

A function the program defines is run as written, whatever its name, as
`-fno-builtin` does. It is the only reading under which all names act alike.
The cost: clang without that flag may use the library's meaning, for an own
`abs` or a constant-size `memcpy` even at `-O0`, so Vereda may report an error
that such a build does not show.

After compiling, the front end lists the functions the modules define, asks
clang which of them are builtins (`__has_builtin`), and if there are any
compiles again with `-fno-builtin-<name>` for each, in every unit. The loader
gives every function LLVM's attribute of the same meaning for each library
name the module defines, which covers names only LLVM knows and IR inputs. A
name given to a static function is left alone by clang and gets the attribute
too. The cost for a program without such names is one `llvm-nm` run on bitcode
and one preprocessor run, about 30 ms together.

## What the headers promise

The attributes of a header's declaration pass to the program's definition of
that name and to its calls, with `-fno-builtin` too. A `malloc` returning the
same static block twice kept `noalias`, so LLVM took the two results for
distinct and a reachable error was proved absent, on main as well. The loader
now drops from every defined function and its calls what an attribute says of
the body: memory effects, willreturn, nofree and the like, noalias and
alignment of the result (also the assume clang writes for `alloc_align`),
allocsize, allockind, returned, captures and readonly of parameters.
function-attrs, which runs later, infers from the body what is true.

This holds for the program's own attributes too. In the IR they look the same
as a header's, and no name list tells them apart: LLVM and clang know `malloc`
and `strdup`, but not `tempnam` or `pthread_self`, which glibc declares malloc
and const. Only an assumption goes, so no error is lost. One reading differs
from every build: compilers drop a call to a pure or const function whose
result is unused, and Vereda runs its body.

Two attributes stay. `nonnull` binds the caller; Vereda checks it, as UBSan
does. For `noreturn`, clang ends the body and the code after the call in
`unreachable`, so an own `exit` that returns cannot go on. This is undefined
(C17 6.7.4p8), the compiled program crashes with `-fno-builtin` too, and
Vereda reports the unreachable, but unreach-call alone does not select that
check and answers SUCCESSFUL.

Not changed: a library model that calls another library function runs the
program's own one, as `strdup` with an own `strlen`.

## Measurements

A sweep defined each of 938 names that Vereda's sources and models mention
as a function of zero to four arguments that counts its calls and returns 7.
All run their own body, in a safe and a false program each. With null arguments under valid-memsafety, nine crashed the
loader, which read arguments the library function has and the program's lacks
(`memchr` with one); it now looks at declared functions only.

A sample of 24 sv-benchmarks tasks that define a builtin's name (strlcpy,
strdup, strlen, memcpy, strchr, strtol and others) gave the same verdict
before and after, with no wrong one: 15 decided, one UNKNOWN and eight timeouts
at 60 s.

Five imported ESBMC tests of programs that define fma, fabs, remainder or
nearbyint now give the answer they expect and run as CORE.

The search for a repeated state still declines a function with a library name,
so a loop that never ends because of one can be UNKNOWN.

Follow-up issues: none
